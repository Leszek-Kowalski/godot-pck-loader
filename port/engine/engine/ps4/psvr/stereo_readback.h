// SPDX-License-Identifier: MIT
#pragma once

#include "servers/rendering/rendering_device.h"

// One vertical GPU atlas permits one fenced CPU read instead of one per eye.
class PsvrStereoReadback {
    RID atlas;
    bool atlas_allowed = true;

public:
    void clear(RenderingDevice *rd)
    {
        if (rd && atlas.is_valid() && rd->texture_is_valid(atlas))
            rd->free_rid(atlas);
        atlas = RID();
        atlas_allowed = true;
    }

    Vector<uint8_t> read(RenderingDevice *rd, RID source, const RenderingDevice::TextureFormat &format, bool &batched)
    {
        using RD = RenderingDevice;
        batched = false;
        if (!rd || !rd->texture_is_valid(source) || !format.width || !format.height ||
            format.width > 4096 || format.height > 4096 || format.array_layers != 2 ||
            format.depth != 1 || format.mipmaps != 1 || format.samples != RD::TEXTURE_SAMPLES_1 ||
            !(format.usage_bits & RD::TEXTURE_USAGE_CAN_COPY_FROM_BIT) ||
            (format.format != RD::DATA_FORMAT_R8G8B8A8_UNORM && format.format != RD::DATA_FORMAT_R8G8B8A8_SRGB &&
             format.format != RD::DATA_FORMAT_B8G8R8A8_UNORM && format.format != RD::DATA_FORMAT_B8G8R8A8_SRGB))
            return {};
        const size_t eye_bytes = size_t(format.width) * format.height * 4;
        if (atlas.is_valid() && rd->texture_is_valid(atlas)) {
            RD::TextureFormat old = rd->texture_get_format(atlas);
            if (old.format != format.format || old.width != format.width || old.height != format.height * 2)
                clear(rd);
        }
        if (atlas_allowed && (!atlas.is_valid() || !rd->texture_is_valid(atlas))) {
            RD::TextureFormat packed = format;
            packed.texture_type = RD::TEXTURE_TYPE_2D;
            packed.array_layers = 1;
            packed.height *= 2;
            packed.is_resolve_buffer = false;
            // NOT CPU_READ: Godot maps those textures without waiting for queued GPU copies.
            packed.usage_bits = RD::TEXTURE_USAGE_CAN_COPY_FROM_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
            atlas = rd->texture_create(packed, RD::TextureView());
        }
        if (atlas_allowed && atlas.is_valid() && rd->texture_is_valid(atlas) &&
            rd->texture_copy(source, atlas, Vector3(), Vector3(), Vector3(format.width, format.height, 1), 0, 0, 0, 0) == OK &&
            rd->texture_copy(source, atlas, Vector3(), Vector3(0, format.height, 0), Vector3(format.width, format.height, 1), 0, 0, 1, 0) == OK) {
            Vector<uint8_t> data = rd->texture_get_data(atlas, 0);
            if (size_t(data.size()) == eye_bytes * 2) {
                batched = true;
                return data;
            }
        }
        // Preserve the working path if this driver cannot create/copy the atlas.
        // Read first so any queued atlas copies finish BEFORE freeing their target.
        Vector<uint8_t> left = rd->texture_get_data(source, 0);
        Vector<uint8_t> right = rd->texture_get_data(source, 1);
        clear(rd);
        atlas_allowed = false; // Do not retry a failed allocation/copy every frame this session.
        if (size_t(left.size()) != eye_bytes || size_t(right.size()) != eye_bytes)
            return {};
        left.append_array(right);
        return left;
    }
};
