#pragma once
#include "ObjectBase.h"

namespace scene
{

    class Sky : public ObjectBase
    {
    public:

        Sky(HashID id);
        ~Sky() override = default;

        void SubmitCommands(renderer::Renderer& renderer, bool bShadowPass) override;
        void SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets) override;
        void Update(const UpdateParam& updateInfo) override;
    };
}
