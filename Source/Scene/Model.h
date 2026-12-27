#pragma once
#include "ObjectBase.h"

namespace scene
{
    class Model : public ObjectBase
    {
    public:
        Model(HashID id);
        ~Model() override = default;

        void SubmitCommands(renderer::Renderer& renderer, bool bShadowPass) override;
        void SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets) override;
        void Update(const UpdateParam& updateInfo) override;
    };
}
