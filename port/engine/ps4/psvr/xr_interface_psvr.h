// SPDX-License-Identifier: MIT
#pragma once

#include "servers/xr/xr_interface.h"
#include "servers/xr/xr_positional_tracker.h"
#include "servers/xr/xr_controller_tracker.h"
#include "hmd.h"
#include "reproj.h"
#include "tracker.h"
#include "move.h"
#include "sample_clock.h"
#include "stereo_readback.h"

class PSVRInterface : public XRInterface {
    GDCLASS(PSVRInterface, XRInterface);
    int hmd_module = -1, tracker_module = -1, camera_module = -1, videoout_module = -1;
    HmdState hmd{};
    TrackerState tracker{};
    Ref<XRPositionalTracker> head;
    Ref<XRControllerTracker> hands[MOVE_MAX];
    MoveController moves[MOVE_MAX];
    int move_module = -1;
    Transform3D eye_transform[2], head_transform;
    ReprojPose render_pose{};
    PsvrSampleClock sample_clock;
    PsvrStereoReadback stereo_readback;
    uint64_t readback_usec = 0, submit_usec = 0;
    uint32_t timing_samples = 0, batched_samples = 0;
    bool timing_warmup = true;
    float uv[2][4]{};
    bool initialized = false, pending_cleanup = false, tracked = false;
    bool shutdown();
    void update_tracking();
    void update_moves();
    void render_failure(const char *message);

protected:
    static void _bind_methods() {}

public:
    StringName get_name() const override { return "PSVR"; }
    uint32_t get_capabilities() const override { return XR_STEREO | XR_VR; }
    Dictionary get_system_info() override;
    bool is_initialized() const override { return initialized || pending_cleanup; }
    bool initialize() override;
    void uninitialize() override;
    Size2 get_render_target_size() override;
    uint32_t get_view_count() override { return 2; }
    Transform3D get_camera_transform() override;
    Transform3D get_transform_for_view(uint32_t view, const Transform3D &camera) override;
    Projection get_projection_for_view(uint32_t view, double aspect, double near, double far) override;
    TypedArray<Projection> get_camera_projections(const StringName &tracker_name, double aspect, double near, double far) override;
    TypedArray<Transform3D> get_camera_offsets(const StringName &tracker_name) override;
    TrackingStatus get_tracking_status() const override { return tracked ? XR_NORMAL_TRACKING : XR_NOT_TRACKING; }
    void process() override;
    Vector<RenderingServerTypes::BlitToScreen> post_draw_viewport(RID target, const Rect2 &screen) override;
    void end_frame() override;
    bool finish() { return shutdown(); }
    ~PSVRInterface();
};

void register_psvr_interface();
void unregister_psvr_interface();
