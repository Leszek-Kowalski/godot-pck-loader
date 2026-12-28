"""Compile actual tracking-update/pose-validation method bodies with tiny host types.
Checks last-good state transactions; no claim about GPU/SDK reprojection execution.
"""
from pathlib import Path
import subprocess
import tempfile

source = (Path(__file__).resolve().parents[1] / 'engine/ps4/psvr/xr_interface_psvr.cpp').read_text()
pose = source.split('bool pose_transform(', 1)[1].split('Transform3D scaled_pose(', 1)[0]
update = source.split('void PSVRInterface::update_tracking()', 1)[1].split('void PSVRInterface::update_moves()', 1)[0]
post = source.split('Vector<RenderingServerTypes::BlitToScreen> PSVRInterface::post_draw_viewport(', 1)[1].split('void PSVRInterface::end_frame()', 1)[0]
assert 'if (!render_pose.timestamp)' in post and 'if (!tracked)' not in post
assert 'psvr_compositor_submit(nullptr' not in post, 'No intentional tracking-loss blackout'
program = r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <cstdio>
using real_t = double;
struct Vector3 {
 double x=0,y=0,z=0;
 Vector3() = default;
 Vector3(double a,double b,double c):x(a),y(b),z(c){}
 bool is_finite() const {return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z);}
 Vector3 operator+(const Vector3&v)const{return {x+v.x,y+v.y,z+v.z};}
 Vector3 operator*(double n)const{return {x*n,y*n,z*n};}
 double distance_to(const Vector3&v)const{return std::sqrt((x-v.x)*(x-v.x)+(y-v.y)*(y-v.y)+(z-v.z)*(z-v.z));}
};
struct Quaternion {
 double x=0,y=0,z=0,w=1;
 Quaternion()=default;
 Quaternion(double a,double b,double c,double d):x(a),y(b),z(c),w(d){}
 bool is_finite()const{return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z)&&std::isfinite(w);}
 double length_squared()const{return x*x+y*y+z*z+w*w;}
 Quaternion normalized()const{double n=std::sqrt(length_squared());return{x/n,y/n,z/n,w/n};}
};
namespace Math { inline bool is_finite(double n){return std::isfinite(n);} }
struct Basis {Quaternion q;Basis()=default;explicit Basis(Quaternion v):q(v){} Quaternion get_rotation_quaternion()const{return q;}};
struct Transform3D {Basis basis;Vector3 origin;Transform3D()=default;Transform3D(Basis b,Vector3 p):basis(b),origin(p){}};
struct TrackerPose {float px=0,py=0,pz=0,qx=0,qy=0,qz=0,qw=1;};
struct TrackerState {int last_result_rc=0,status=1,position_quality=9,orientation_quality=9;uint64_t timestamp=1;TrackerPose device_pose,eye_pose[2];};
struct ReprojPose {float position[3]{},orientation[4]{};uint64_t timestamp=0;};
struct Head {bool valid=false;void invalidate_pose(const char*){valid=false;}void set_pose(const char*,Transform3D,Vector3,Vector3){valid=true;}};
struct Clock {bool fresh(uint64_t sample,uint64_t){return sample!=0;}};
inline uint64_t sceKernelGetProcessTime(){return 1000;}
inline void tracker_update(TrackerState*){}
class PSVRInterface {
 public: bool tracked=false;TrackerState tracker;Clock sample_clock;Transform3D eye_transform[2],head_transform;ReprojPose render_pose;Head storage;Head *head=&storage;
 void update_tracking();
};
'''
program += '\nbool pose_transform(' + pose + '\nvoid PSVRInterface::update_tracking()' + update
program += r'''
int main(){
 PSVRInterface p;
 assert(!p.render_pose.timestamp && !p.tracked);
 p.tracker.device_pose.px=4;
 p.tracker.eye_pose[0].px=3.97f;p.tracker.eye_pose[1].px=4.03f;
 p.update_tracking();assert(p.tracked && p.storage.valid && p.render_pose.timestamp==1);
 auto left=p.eye_transform[0].origin.x, right=p.eye_transform[1].origin.x, center=p.head_transform.origin.x;
 assert(center>3.99 && center<4.01);
 // Failed second-eye validation must not partially replace the first eye.
 p.tracker.timestamp=2;p.tracker.device_pose.px=50;p.tracker.eye_pose[0].px=49.97f;
 p.tracker.eye_pose[1].qw=std::numeric_limits<float>::quiet_NaN();
 p.update_tracking();assert(!p.tracked && !p.storage.valid && p.render_pose.timestamp==1);
 assert(p.eye_transform[0].origin.x==left && p.eye_transform[1].origin.x==right && p.head_transform.origin.x==center);
 p.tracker.eye_pose[1].qw=1;p.tracker.position_quality=0;
 p.update_tracking();assert(!p.tracked && !p.storage.valid && p.render_pose.timestamp==1);
 p.tracker.position_quality=9;p.tracker.timestamp=0;
 p.update_tracking();assert(!p.tracked && p.render_pose.timestamp==1);
 p.tracker.timestamp=3;p.tracker.eye_pose[1].px=49.97f;
 p.update_tracking();assert(!p.tracked && p.render_pose.timestamp==1 && p.eye_transform[0].origin.x==left);
 p.tracker.eye_pose[1].px=50.03f;
 p.update_tracking();assert(p.tracked && p.storage.valid && p.render_pose.timestamp==3 && p.head_transform.origin.x>49.99);
 puts("PASS: actual tracking method/pose validator retain all last-good views on invalid/stale/zero-IPD samples, recover honestly; render policy forbids intentional blackout");
}
'''
with tempfile.TemporaryDirectory(prefix='psvr-hold-test-') as temporary:
    root = Path(temporary)
    (root / 'test.cpp').write_text(program)
    subprocess.run(['clang++','-std=c++17','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fno-sanitize-recover=all',str(root/'test.cpp'),'-o',str(root/'test')],check=True)
    subprocess.run([str(root/'test')],check=True)
