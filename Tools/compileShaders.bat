@echo off
setlocal EnableDelayedExpansion

set "SHADER_DIR=%~1"
set "OUTPUT_DIR=%~2"
set "ASM_DIR=%~3"
set "DXC=%VULKAN_SDK%\bin\dxc.exe"

mkdir "%OUTPUT_DIR%" 2>nul
mkdir "%ASM_DIR%" 2>nul
del /f /q /a:-d "%OUTPUT_DIR%\*.spv" 2>nul

for %%S in (
    VsOutline
    VsBasicWithShadow
    VsSimple
    VsSkybox
    VsTexture
    VsScreen
    VsShadow
    VsDeferred
    VsDebugColor
) do (
    "%DXC%" -spirv -O2 -T vs_5_1 -E main -fvk-invert-y -fvk-use-dx-layout "%SHADER_DIR%\%%S.hlsl" -Fo "%OUTPUT_DIR%\%%S.spv" -Fc "%ASM_DIR%\%%S.asm"
    if not "!errorlevel!"=="0" exit /b 1
)

for %%S in (
    PsOutline
    PsBasicWithShadow
    PsBasicWithShadowMRT
    PsShadow
    PsTexture
    PsSkybox
    PsSkyboxMRT
    PsColor
    PsColorMRT
    PsColorWithShadow
    PsDeferred
    PsTextureMRT
    PsImGui
) do (
    "%DXC%" -spirv -O2 -T ps_5_1 -E main -fvk-use-dx-layout "%SHADER_DIR%\%%S.hlsl" -Fo "%OUTPUT_DIR%\%%S.spv" -Fc "%ASM_DIR%\%%S.asm"
    if not "!errorlevel!"=="0" exit /b 1
)

exit /b 0