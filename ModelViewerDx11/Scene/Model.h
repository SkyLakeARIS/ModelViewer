#pragma once
#include "ObjectBase.h"

namespace scene
{
    class Model : public ObjectBase
    {
    public:
        Model();
        ~Model() override;

        void SubmitCommands(renderer::Renderer& renderer, bool bShadowPass) override;
        void Update(const UpdateParam& updateInfo) override;
        void Draw(renderer::Renderer& renderer);
        void DrawShadow(renderer::Renderer& renderer);

    private:

        XMMATRIX mMatRotation;
        XMMATRIX mMatScale;

        bool mbHighlight;
        bool mbActiveEmissive;
    };
}
