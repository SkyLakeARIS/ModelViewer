#pragma once
#include "ObjectBase.h"

namespace scene
{
    class Floor : public ObjectBase
    {
    public:
        Floor(HashID id);
        ~Floor() override = default;

        void SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets) override;
        void Update(const UpdateParam& updateInfo) override;

    };
}
