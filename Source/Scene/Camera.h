#pragma once
#include "../Core/MathPrerequisites.h"
#include "../Util/Type.h"

namespace scene
{
    class Camera final
    {
    public:
        Camera(XMVECTOR vEye, XMVECTOR vLookAt, XMVECTOR vUp, int16_t windowWidth, int16_t windowHeight);
        ~Camera();

        void Update();

        void RotateAxis(float yawRad, float pitchRad);

        void AddRadiusSphere(float scaleFactor);
        void AddHeight(float height);

        void ChangeFocus(XMFLOAT3 newFocus);
        void ChangeResolution(const XMINT2& newResolution);

        float GetFov() const;
        float GetAspectRatio() const;
        XMFLOAT3 GetCameraPositionFloat() const;
        XMVECTOR GetCameraPositionVector() const;

        inline XMMATRIX GetViewMatrix() const;
        inline XMMATRIX GetViewProjectionMatrix() const;
        inline const XMMATRIX& GetViewProjectionMatrixInverse() const;
        inline XMMATRIX GetProjectionMatrix() const;
        inline XMMATRIX GetOrthographicMatrix() const;
        XMFLOAT3 GetEye() const;

    private:

        XMFLOAT2    mAnglesRad;         // (가상의) 구면에서의 위치를 계산하기 위한 각, x == pi, y == theta
        XMVECTOR    mPositionInSphere;  // (가상의) 구면에서의 좌표

        float       mRadiusOfSphere;    // 반지름, 구체 크기

        XMVECTOR    mvEye;              // 구면 좌표에서 계산된 실제 카메라 위치
        XMVECTOR    mvLookAtCenter;     // 구체의 중심(궤도 카메라의 초점)
        XMVECTOR    mvUp;

        XMVECTOR    mvForward;          // 필요없음.
        XMVECTOR    mvRight;            // 필요없음.

        float       mFov;
        uint32_t      mScreenWidth;
        uint32_t      mScreenHeight;

        XMMATRIX    mMatView;
        XMMATRIX    mMatProjection;
        XMMATRIX    mMatViewProjection;
        XMMATRIX    mMatViewProjectionInverse;
        XMMATRIX    mMatOrthographic;
    };

    inline XMMATRIX Camera::GetViewMatrix() const
    {
        return mMatView;
    }

    inline XMMATRIX Camera::GetProjectionMatrix() const
    {
        return mMatProjection;
    }

    inline XMMATRIX Camera::GetViewProjectionMatrix() const
    {
        return mMatViewProjection;
    }

    inline const XMMATRIX& Camera::GetViewProjectionMatrixInverse() const
    {
        return mMatViewProjectionInverse;
    }

    inline XMMATRIX Camera::GetOrthographicMatrix() const
    {
        return mMatOrthographic;
    }
}
