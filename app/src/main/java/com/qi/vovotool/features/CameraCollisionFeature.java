package com.qi.vovotool;

final class CameraCollisionFeature extends GraphicsToggleFeature {
    static final String KEY = "disable_camera_collision";
    static final FeatureState CAMERA_COLLISION_STATE =
            new FeatureState("cameraCollisionState", 2, NativeBridge::cameraCollisionState);

    CameraCollisionFeature() {
        super(KEY, "禁用镜头碰撞处理", "镜头碰撞处理保持原样", CAMERA_COLLISION_STATE);
    }

    @Override
    void configure(boolean enabled) {
        NativeBridge.configureCameraCollision(enabled);
    }
}
