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
        void Update(const UpdateParam& updateInfo) override;

    private:
        HashID mBlendHash;
    };

}
