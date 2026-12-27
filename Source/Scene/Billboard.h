#pragma once
#include "ObjectBase.h"


namespace scene
{
    class Billboard : public ObjectBase
    {
    public:
        Billboard(HashID id);
        ~Billboard() override;

        void SubmitCommands(renderer::Renderer& renderer, bool bShadowPass) override;
        void SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets) override;
        void Update(const UpdateParam& updateInfo) override;

    };

}
