// SPDX-License-Identifier: MIT
#include "xr_interface_psvr.h"

#include "compositor.h"
#include "log.h"
#include "psvr_display.h"
#include "core/os/os.h"
#include "core/config/project_settings.h"
#include "core/object/class_db.h"
#include "core/string/print_string.h"
#include "servers/rendering/rendering_device.h"
#include "servers/rendering/renderer_rd/storage_rd/texture_storage.h"
#include "servers/xr/xr_server.h"
#include <orbis/GnmDriver.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>
#include <orbis/libkernel.h>

namespace {
Ref<PSVRInterface> interface;

bool load_module(const char *name, uint32_t id, int &handle)
{
    if (handle >= 0)
        return true;
    if (id & 0x80000000u)
        LOG("load %s: internal module rc=0x%08x", name, sceSysmoduleLoadModuleInternal((OrbisSysModuleInternal)id));
    else if (id)
        LOG("load %s: public module rc=0x%08x", name, sceSysmoduleLoadModule((OrbisSysModule)id));
    // Modules stay resident for the engine process, including the VideoOut borrowed
    // from Mesa. Never unload their code underneath a retained SDK cleanup callback.
    const char *sandbox = sceKernelGetFsSandboxRandomWord();
    if (!sandbox || !*sandbox) {
        print_error("PSVR: cannot resolve the application sandbox module path.");
        return false;
    }
    String path = vformat("/%s/common/lib/%s.sprx", String::utf8(sandbox), name);
    int result = 0;
    handle = sceKernelLoadStartModule(path.utf8().get_data(), 0, nullptr, 0, nullptr, &result);
    LOG("load %s: handle=0x%08x, start result=0x%08x", name, (unsigned)handle, (unsigned)result);
    if (handle < 0 || result < 0) {
        print_error(vformat("PSVR: cannot load %s (handle=%d, result=%d).", name, handle, result));
        handle = -1;
        return false;
    }
    return true;
}

bool pose_transform(const TrackerPose &pose, Transform3D &out)
{
    Vector3 position(pose.px, pose.py, pose.pz);
    Quaternion rotation(pose.qx, pose.qy, pose.qz, pose.qw);
    if (!position.is_finite() || !rotation.is_finite() || !Math::is_finite(rotation.length_squared()) || rotation.length_squared() < 0.001)
        return false;
    out = Transform3D(Basis(rotation.normalized()), position);
    return true;
}

Transform3D scaled_pose(Transform3D pose)
{
    pose.origin *= XRServer::get_singleton()->get_world_scale();
    return XRServer::get_singleton()->get_reference_frame() * pose;
}
} // namespace

Dictionary PSVRInterface::get_system_info()
{
    Dictionary info;
    info["XRRuntimeName"] = "PS4 native HMD reprojection";
    info["XRSystemName"] = "PlayStation VR";
    return info;
}

bool PSVRInterface::initialize()
{
    if (is_initialized())
        return false;
    if (!RenderingDevice::get_singleton() || OS::get_singleton()->is_separate_thread_rendering_enabled() ||
        XRServer::get_xr_mode() == XRServer::XRMODE_OFF ||
        (XRServer::get_xr_mode() == XRServer::XRMODE_DEFAULT && !(bool)GLOBAL_GET("xr/shaders/enabled"))) {
        print_error("PSVR requires Vulkan, enabled XR shaders and the single render-thread path.");
        return false;
    }
    log_init();
    LOG("PSVR initialize requested");
    if (!godot_psvr_display_available()) {
        print_error("PSVR: display lease unavailable; draw one TV frame before initializing PSVR.");
        LOG("PSVR startup deferred: no exclusive Mesa scanout");
        return false;
    }
    int32_t user = -1;
    const int user_rc = sceUserServiceGetInitialUser(&user);
    LOG("PSVR initial user lookup rc=0x%08x", (unsigned)user_rc);
    if (user_rc != 0)
        return false;
    if (!load_module("libSceHmd", 0x80000022, hmd_module) ||
        !load_module("libSceVrTracker", 0x80000023, tracker_module) ||
        !load_module("libSceCamera", 0x019a, camera_module) ||
        !load_module("libSceVideoOut", 0, videoout_module) ||
        !hmd_init(hmd_module, &hmd) || !hmd_open(user, &hmd) ||
        !tracker_start(tracker_module, camera_module, hmd.handle, &tracker) ||
        !tracker_run_thread() || !psvr_compositor_start(hmd_module, videoout_module)) {
        pending_cleanup = true;
        shutdown();
        print_error("PSVR startup failed. See the preceding native service/mode diagnostics; TV fallback remains available after cleanup.");
        return false;
    }
    const HmdFieldOfView &f = hmd.fov;
    for (unsigned eye = 0; eye < 2; ++eye) {
        uv[eye][0] = 1.0f / (f.tan_out + f.tan_in);
        uv[eye][1] = 1.0f / (f.tan_top + f.tan_bottom);
        uv[eye][2] = (eye == 0 ? f.tan_out : f.tan_in) * uv[eye][0];
        uv[eye][3] = f.tan_top * uv[eye][1];
    }
    render_pose = {};
    sample_clock = {};
    render_pose.orientation[3] = 1;
    head.instantiate();
    head->set_tracker_type(XRServer::TRACKER_HEAD);
    head->set_tracker_name("head");
    head->set_tracker_desc("PlayStation VR calibrated head/eye tracking");
    XRServer::get_singleton()->add_tracker(head);
    tracker_set_main_user(user);
    // Move is optional: missing/asleep controllers must not break working headset VR.
    if (load_module("libSceMove", 0x008f, move_module) && move_start(move_module, user, moves)) {
        for (int i = 0; i < MOVE_MAX; ++i) {
            hands[i].instantiate();
            hands[i]->set_tracker_type(XRServer::TRACKER_CONTROLLER);
            // shortcut: SDK slot 0/1 maps to left/right; add reassignment when needed.
            hands[i]->set_tracker_name(i == 0 ? "left_hand" : "right_hand");
            hands[i]->set_tracker_hand(i == 0 ? XRPositionalTracker::TRACKER_HAND_LEFT : XRPositionalTracker::TRACKER_HAND_RIGHT);
            hands[i]->set_tracker_desc("PS Move native camera/IMU tracking (SDK slot order)");
            hands[i]->set_tracker_profile("psmove");
            XRServer::get_singleton()->add_tracker(hands[i]);
        }
    } else {
        print_error("PS Move unavailable; headset tracking remains active. See native log.");
    }
    initialized = true;
    XRServer::get_singleton()->set_primary_interface(Ref<XRInterface>(this));
    print_line(vformat("PSVR initialized: calibrated stereo, native reprojection, retired %dx%d eye slots; CPU readback bring-up path.", PSVR_EYE_WIDTH, PSVR_EYE_HEIGHT));
    return true;
}

bool PSVRInterface::shutdown()
{
    for (auto &hand : hands)
        if (hand.is_valid())
            hand->invalidate_pose("default");
    if (!psvr_compositor_stop() || !move_stop(moves) || !tracker_stop(tracker_module, camera_module) || !hmd_stop(hmd_module, &hmd)) {
        pending_cleanup = true;
        return false;
    }
    XRServer *server = XRServer::get_singleton();
    if (server) {
        if (server->get_primary_interface().ptr() == this)
            server->set_primary_interface(Ref<XRInterface>());
        if (head.is_valid())
            server->remove_tracker(head);
        for (auto &hand : hands)
            if (hand.is_valid())
                server->remove_tracker(hand);
    }
    for (auto &hand : hands)
        hand.unref();
    head.unref();
    stereo_readback.clear(RenderingDevice::get_singleton());
    readback_usec = submit_usec = 0;
    timing_samples = batched_samples = 0;
    timing_warmup = true;
    initialized = pending_cleanup = tracked = false;
    return true;
}

void PSVRInterface::uninitialize()
{
    if (!shutdown())
        print_error("PSVR shutdown incomplete; native resources and modules retained for retry.");
}

void PSVRInterface::update_tracking()
{
    tracked = false;
    tracker_update(&tracker);
    const bool fresh = sample_clock.fresh(tracker.timestamp, sceKernelGetProcessTime());
    const bool position = tracker.position_quality == 6 || tracker.position_quality == 9;
    const bool orientation = tracker.orientation_quality == 6 || tracker.orientation_quality == 9;
    Transform3D device, eyes[2];
    // Validate a whole sample before replacing the last good display pose.
    if (tracker.last_result_rc != 0 || tracker.status != 1 || !position || !orientation ||
        !fresh ||
        !pose_transform(tracker.device_pose, device) ||
        !pose_transform(tracker.eye_pose[0], eyes[0]) || !pose_transform(tracker.eye_pose[1], eyes[1])) {
        head->invalidate_pose("default");
        return;
    }
    const real_t separation = eyes[0].origin.distance_to(eyes[1].origin);
    if (separation <= 0 || !Math::is_finite(separation)) {
        head->invalidate_pose("default");
        return;
    }
    eye_transform[0] = eyes[0];
    eye_transform[1] = eyes[1];
    head_transform = eye_transform[0];
    head_transform.origin = (eye_transform[0].origin + eye_transform[1].origin) * 0.5;
    head->set_pose("default", head_transform, Vector3(), Vector3());
    render_pose.position[0] = device.origin.x;
    render_pose.position[1] = device.origin.y;
    render_pose.position[2] = device.origin.z;
    Quaternion q = device.basis.get_rotation_quaternion();
    render_pose.orientation[0] = q.x;
    render_pose.orientation[1] = q.y;
    render_pose.orientation[2] = q.z;
    render_pose.orientation[3] = q.w;
    render_pose.timestamp = tracker.timestamp;
    tracked = true;
}

void PSVRInterface::update_moves()
{
    move_update(moves);
    for (int i = 0; i < MOVE_MAX; ++i) {
        if (hands[i].is_null())
            continue;
        const MoveController &c = moves[i];
        hands[i]->set_input("trigger", float(c.trigger) / 255.0f);
        hands[i]->set_input("trigger_click", c.tracked && (c.trigger >= 128 || (c.buttons & MOVE_BUTTON_MOVE) != 0));
        hands[i]->set_input("move_button", (c.buttons & MOVE_BUTTON_MOVE) != 0);
        hands[i]->set_input("menu_button", (c.buttons & MOVE_BUTTON_START) != 0);
        hands[i]->set_input("ax_button", (c.buttons & MOVE_BUTTON_CROSS) != 0);
        hands[i]->set_input("by_button", (c.buttons & MOVE_BUTTON_CIRCLE) != 0);
        hands[i]->set_input("square_button", (c.buttons & MOVE_BUTTON_SQUARE) != 0);
        hands[i]->set_input("triangle_button", (c.buttons & MOVE_BUTTON_TRIANGLE) != 0);
        TrackerPose pose{};
        pose.px = c.track.position[0];
        pose.py = c.track.position[1];
        pose.pz = c.track.position[2];
        pose.qx = c.track.orientation[0];
        pose.qy = c.track.orientation[1];
        pose.qz = c.track.orientation[2];
        pose.qw = c.track.orientation[3];
        Transform3D transform;
        if (!c.tracked || !pose_transform(pose, transform)) {
            hands[i]->invalidate_pose("default");
            continue;
        }
        // SDK prediction stays in tracker space; grip/model offsets belong to the game.
        const auto confidence = c.track.position_quality == 9 && c.track.orientation_quality == 9 ?
            XRPose::XR_TRACKING_CONFIDENCE_HIGH : XRPose::XR_TRACKING_CONFIDENCE_LOW;
        hands[i]->set_pose("default", transform, Vector3(), Vector3(), confidence);
    }
}

void PSVRInterface::process()
{
    if (pending_cleanup) {
        shutdown();
        return;
    }
    if (!initialized)
        return;
    if (!hmd_handle_valid(&hmd)) {
        render_failure("Headset handle became invalid.");
        return;
    }
    update_tracking();
    update_moves();
}

Size2 PSVRInterface::get_render_target_size()
{
    return Size2(PSVR_EYE_WIDTH, PSVR_EYE_HEIGHT);
}

Transform3D PSVRInterface::get_camera_transform()
{
    return scaled_pose(head_transform);
}

Transform3D PSVRInterface::get_transform_for_view(uint32_t view, const Transform3D &camera)
{
    ERR_FAIL_COND_V(view >= 2, camera);
    return camera * scaled_pose(eye_transform[view]);
}

Projection PSVRInterface::get_projection_for_view(uint32_t view, double, double near, double far)
{
    Projection projection;
    ERR_FAIL_COND_V(view >= 2 || near <= 0 || far <= near, projection);
    const HmdFieldOfView &f = hmd.fov;
    projection.set_frustum(-(view == 0 ? f.tan_out : f.tan_in) * near,
        (view == 0 ? f.tan_in : f.tan_out) * near, -f.tan_bottom * near, f.tan_top * near, near, far);
    return projection;
}

TypedArray<Projection> PSVRInterface::get_camera_projections(const StringName &, double aspect, double near, double far)
{
    TypedArray<Projection> result;
    for (uint32_t view = 0; view < 2; ++view)
        result.push_back(get_projection_for_view(view, aspect, near, far));
    return result;
}

TypedArray<Transform3D> PSVRInterface::get_camera_offsets(const StringName &)
{
    TypedArray<Transform3D> result;
    const Transform3D inverse = head_transform.affine_inverse();
    for (const Transform3D &eye : eye_transform)
        result.push_back(inverse * eye);
    return result;
}

void PSVRInterface::render_failure(const char *message)
{
    print_error(String("PSVR: ") + message);
    pending_cleanup = true;
    shutdown();
}

Vector<RenderingServerTypes::BlitToScreen> PSVRInterface::post_draw_viewport(RID target, const Rect2 &)
{
    if (!initialized || pending_cleanup)
        return {};
    // Keep rendering at the last real pose during occlusion, without claiming it is tracked.
    // No startup pose/time is fabricated; the SDK still owns late rotational reprojection.
    if (!render_pose.timestamp)
        return {};
    RenderingDevice *rd = RenderingDevice::get_singleton();
    RID color = RendererRD::TextureStorage::get_singleton()->render_target_get_rd_texture(target);
    if (!rd->texture_is_valid(color)) {
        render_failure("XR viewport has no readable color target.");
        return {};
    }
    RD::TextureFormat format = rd->texture_get_format(color);
    bool bgra = format.format == RD::DATA_FORMAT_B8G8R8A8_UNORM || format.format == RD::DATA_FORMAT_B8G8R8A8_SRGB;
    bool rgba = format.format == RD::DATA_FORMAT_R8G8B8A8_UNORM || format.format == RD::DATA_FORMAT_R8G8B8A8_SRGB;
    if ((!bgra && !rgba) || format.width != PSVR_EYE_WIDTH || format.height != PSVR_EYE_HEIGHT ||
        format.array_layers != 2 || format.mipmaps != 1 || format.samples != RD::TEXTURE_SAMPLES_1 ||
        !(format.usage_bits & RD::TEXTURE_USAGE_CAN_COPY_FROM_BIT)) {
        render_failure("Unsupported XR viewport format; require two native-sized RGBA8/BGRA8 layers, no HDR/MSAA.");
        return {};
    }
    // Synchronous readback completes Godot's Vulkan work. Native uses separate,
    // label-retired copies; ac_orbis_wait_gpu_idle cannot fence the HMD compute queue.
    const uint64_t start = sceKernelGetProcessTime();
    bool batched = false;
    Vector<uint8_t> stereo = stereo_readback.read(rd, color, format, batched);
    const uint64_t copied = sceKernelGetProcessTime();
    const size_t expected = PSVR_EYE_WIDTH * PSVR_EYE_HEIGHT * 4;
    if ((size_t)stereo.size() != expected * 2 ||
        !psvr_compositor_submit(stereo.ptr(), stereo.ptr() + expected, expected, bgra, uv, &render_pose)) {
        render_failure("Stereo readback/submission failed.");
        return {};
    }
    readback_usec += copied - start;
    submit_usec += sceKernelGetProcessTime() - copied;
    batched_samples += batched ? 1 : 0;
    if (++timing_samples == (timing_warmup ? 120u : 1200u)) {
        LOG("PSVR timing: readback=%llu us, native_copy=%llu us; batch=%u/%u frames (averages, not headset FPS)\n",
                 (unsigned long long)(readback_usec / timing_samples),
                 (unsigned long long)(submit_usec / timing_samples), batched_samples, timing_samples);
        readback_usec = submit_usec = 0;
        timing_samples = batched_samples = 0;
        timing_warmup = false;
    }
    return {}; // Native owns scanout, not a TV mirror blit.
}

void PSVRInterface::end_frame()
{
    // Empty XR mirror blits can skip WSI present. Preserve PS-menu suspend/close here too.
    if (is_initialized() && sceGnmSubmitDone() != 0)
        render_failure("Frame checkpoint failed.");
}

PSVRInterface::~PSVRInterface()
{
    while (!shutdown()) {
        sceGnmSubmitDone();
        sceKernelUsleep(16000);
    }
}

void register_psvr_interface()
{
    ClassDB::register_abstract_class<PSVRInterface>();
    interface.instantiate();
    XRServer::get_singleton()->add_interface(interface);
    print_line("PSVR XR interface registered (inactive until a project initializes it).");
}

void unregister_psvr_interface()
{
    if (interface.is_null())
        return;
    // Do not let Main::cleanup destroy Vulkan/Mesa while a service still owns display memory.
    while (!interface->finish()) {
        sceGnmSubmitDone();
        sceKernelUsleep(16000);
    }
    XRServer::get_singleton()->remove_interface(interface);
    interface.unref();
}
