#include "Camera.h"
#include "../Util/Macro.h"

namespace scene
{
    Camera::Camera(XMVECTOR vEye, XMVECTOR vLookAt, XMVECTOR vUp, int16_t windowWidth, int16_t windowHeight)
        : mPositionInSphere()
        , mRadiusOfSphere(2.0f)
        , mvEye(vEye)
        , mvLookAtCenter(vLookAt)
        , mvUp(vUp)
        , mvForward()
        , mvRight()
        , mScreenWidth(windowWidth)
        , mScreenHeight(windowHeight)
        , mMatView()
        , mMatViewProjectionInverse()
    {
        /*
         * 직교좌표에서 구면좌표로 역계산.
         * 카메라 위치와 가상의 구면 위치와 동기화하기 위함.
         * (반지름) r이 1인 단위 구체로 생각하고 계산한다.
         */
        XMFLOAT3 eyePos;
        XMStoreFloat3(&eyePos, vEye);
        eyePos.x = XMConvertToRadians(eyePos.x);
        eyePos.y = XMConvertToRadians(eyePos.y);
        eyePos.z = XMConvertToRadians(eyePos.z);

        mAnglesRad.x = atanf(eyePos.x / -eyePos.z);
        mAnglesRad.y = acosf(eyePos.y);

        mFov = XMConvertToRadians(60.0f);

        mMatProjection = XMMatrixPerspectiveFovLH(mFov, static_cast<float>(mScreenWidth) / static_cast<float>(mScreenHeight), 0.1f, 500.0f);
        mMatOrthographic = XMMatrixOrthographicOffCenterLH(0.0, static_cast<float>(mScreenWidth), static_cast<float>(mScreenHeight), 0.0, 0.1f, 100.0f);
        mMatViewProjection = mMatView * mMatProjection;
    }

    Camera::~Camera()
    {
    }

    void Camera::Update()
    {
        // (반지름) r이 1인 단위 구체로 생각하고 계산 후, radius만큼 거리를 조정한다.
        XMFLOAT3 positionInSphere;
        positionInSphere.x = sinf(mAnglesRad.y) * sinf(mAnglesRad.x);
        positionInSphere.y = cosf(mAnglesRad.y);
        positionInSphere.z = -(sinf(mAnglesRad.y) * cosf(mAnglesRad.x));

        const XMVECTOR newPositionInOrbit = XMVectorScale(XMLoadFloat3(&positionInSphere), mRadiusOfSphere);
        // 가상의 구체를 통해 얻은 좌표로 실제 위치인 mvLookAtCenter를 중심으로 하는 궤도로 이동
        mvEye = XMVectorAdd(newPositionInOrbit, mvLookAtCenter);

        // MEMO: 업데이트 반영 후 View Matrix 생성.
        mMatView = XMMatrixLookAtLH(mvEye, mvLookAtCenter, mvUp);
        mMatViewProjection = mMatView * mMatProjection;
        XMVECTOR determine;
        mMatViewProjectionInverse = XMMatrixInverse(&determine, mMatViewProjection);
    }

    void Camera::RotateAxis(float yawRad, float pitchRad)
    {
        mAnglesRad.x += yawRad;         // pi, yaw
        mAnglesRad.y += pitchRad;       // theta, pitch

        // pitch만 클램프, yaw는 순환
        // pitch limit는 -85.0~85.0
        constexpr float PITCH_LIMIT = 0.261799f; // 15 degrees
        if (mAnglesRad.x >= XM_2PI)
        {
            mAnglesRad.x -= XM_2PI;
        }
        else if (mAnglesRad.x < 0.0f)
        {
            mAnglesRad.x += XM_2PI;
        }

        if (mAnglesRad.y > (XM_PI - PITCH_LIMIT))
        {
            mAnglesRad.y = XM_PI - PITCH_LIMIT;
        }
        else if (mAnglesRad.y < PITCH_LIMIT)
        {
            mAnglesRad.y = PITCH_LIMIT;
        }
    }

    void Camera::AddRadiusSphere(float scaleFactor)
    {
        constexpr float MAX_RADIUS = 10.0f;
        constexpr float MIN_RADIUS = 0.1f;

        mRadiusOfSphere += scaleFactor * 2.0f;

        if (mRadiusOfSphere > MAX_RADIUS)
        {
            mRadiusOfSphere = MAX_RADIUS;
        }
        else if (mRadiusOfSphere < MIN_RADIUS)
        {
            mRadiusOfSphere = MIN_RADIUS;
        }
    }

    void Camera::AddHeight(float height)
    {
        XMFLOAT3 eye = XMFLOAT3(0.0f, 0.0f, 0.0f);
        XMFLOAT3 lookAt = XMFLOAT3(0.0f, 0.0f, 0.0f);
        XMStoreFloat3(&eye, mvEye);
        XMStoreFloat3(&lookAt, mvLookAtCenter);

        eye.y += height;
        lookAt.y += height;

        mvEye = XMLoadFloat3(&eye);
        mvLookAtCenter = XMLoadFloat3(&lookAt);
    }

    void Camera::ChangeFocus(XMFLOAT3 newFocus)
    {
        mvLookAtCenter = XMLoadFloat3(&newFocus);
    }

    void Camera::ChangeResolution(const XMINT2& newResolution)
    {
        if(mScreenWidth != newResolution.x || mScreenHeight != newResolution.y)
        {
            mScreenWidth = newResolution.x;
            mScreenHeight = newResolution.y;

            mMatProjection = XMMatrixPerspectiveFovLH(mFov, static_cast<float>(mScreenWidth) / static_cast<float>(mScreenHeight), 0.1f, 500.0f);
            mMatOrthographic = XMMatrixOrthographicOffCenterLH(0.0, static_cast<float>(mScreenWidth), static_cast<float>(mScreenHeight), 0.0, 0.1f, 100.0f);
        }
    }

    float Camera::GetFov() const
    {
        return mFov;
    }

    float Camera::GetAspectRatio() const
    {
        return static_cast<float>(mScreenWidth) / static_cast<float>(mScreenHeight);
    }

    XMVECTOR Camera::GetCameraPositionVector() const
    {
        return mvEye;
    }

    XMFLOAT3 Camera::GetCameraPositionFloat() const
    {
        XMFLOAT3 position;
        XMStoreFloat3(&position, mvEye);
        return position;
    }

    XMFLOAT3 Camera::GetEye() const
    {
        XMFLOAT3 eye;
        XMStoreFloat3(&eye, mvEye);
        return eye;
    }

}
