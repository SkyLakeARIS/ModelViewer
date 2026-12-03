# ModelViewer: AI(Claude Code) 작업 기록

## 이 문서에 대해

- **용도:** 사용자가 작성하지 않은(AI가 작성·수정한) 코드를 나중에 밝힐 때 쉽게 찾기 위한 기록입니다.
- **적는 것:** 구현만 적습니다. 항목마다 파일, 신규·수정 여부, 결정한 사람을 적습니다.
- **적지 않는 것:** 스캔·조사·리뷰, 사소한 작업(옵션 한 줄, 키워드 정리, 파일 이동). 규모가 애매하면 묻습니다.
- 비고의 "결정"은 사용자가 정한 것이고, AI는 그 결정대로 구현했습니다. 역할과 업무 룰은 Work_Rules.md에 있습니다.

## 구현 (AI가 코드를 작성하거나 수정함)

| 날짜 | 작업 | 파일 | 비고 |
|---|---|---|---|
| 10-28 | Logger 정적 클래스 추가 (OutputDebugString 출력, 선택적으로 파일 출력, ASSERT 매크로 4종) | Core/Logger.h/.cpp, vcxproj | 설계는 사용자 지시("레벨과 무관하게 전부 output", "파일 출력은 static 변수로 제어") |
| 11-02 | `DescriptorLayout::Initialize`, `Release`, getter 구현 | Renderer/Shader/DescriptorLayout.* | 사용자가 만든 뼈대 위에 작성. 레이아웃 구조(eLayoutType 등)는 사용자 결정 |
| 11-02 | PS HLSL의 set 1 리소스에 `[[vk::binding]]` 달기 | ShaderSources/Ps*.hlsl | |
| 11-05 | VS 8개의 World 행렬을 cbuffer에서 push constant(`CbMatrix MatWorld`)로 전환 | VsBasicWithShadow, DebugColor, Deferred, Outline, Screen, Shadow, Skybox, Texture | |
| 11-07 | PsSkybox와 PsColor를 단일 출력 버전과 MRT 버전으로 분리하고 등록 | PsSkybox(MRT), PsColor(MRT), ShaderModule.h, ResourceManager.cpp, compileShaders.bat | 계기는 ShaderOutputNotConsumed 검증 경고. 분리 방식은 사용자 지시 |
| 11-10 | VS 4개의 프레임 cbuffer를 통합 `CbPerFrame`(set 0, binding 1)으로 교체 | VsShadow, VsSimple, VsTexture, VsSkybox | PerFrameUniformBlock 순서에 맞춤 |
| 11-10 | PsBasicWithShadow를 MRT 버전과 포워드(조명+섀도) 버전으로 분리하고, VsBasicWithShadow가 라이트 데이터를 넘기게 함 | Ps/VsBasicWithShadow, PsBasicWithShadowMRT, 등록 3곳 | 조명 계산은 기존 PsDeferred 코드를 가져옴 |
| 11-10 | Simple 셰이더에 섀도맵 판정 추가(common binding 2·3) | VsSimple, PsSimple | 테스트용. Simple은 곧 걷어낼 예정(사용자 계획) |
| 11-11 | `DescriptorWriteInfo::Texture*`를 `VkImageView ImageView`로 교체하고 사용처 수정 | DescriptorLayout.h, DescriptorSet.cpp, Loader.cpp(5곳) | 구조 변경은 사용자 결정 |
| 11-11 | `DescriptorSet::UpdateDescriptorSet(writeInfos, inFlightIndex)` 오버로드 추가. 기존 함수는 이 오버로드를 루프로 호출 | DescriptorSet.h/.cpp | 형태는 AI가 제안하고 사용자가 채택. 범위 ASSERT는 사용자 승인 |
| 11-11 | FrameContext::Initialize의 writeInfo 채우기를 칸 종류별로 분리(텍스처 칸에 섀도맵 뷰, 샘플러 칸에 샘플러) | FrameContext.cpp | 함수 본체는 사용자가 작성, AI는 점검과 그 부분 수정 |
| 11-11 | PsSimple에서 머티리얼 cbuffer 제거, 그림자 색을 고정값으로 | PsSimple | 0.2를 넣었고 사용자가 0.4로 조정 |
| 11-11 | Loader 텍스처 조회를 nullptr 체크에서 ASSERT로 변경 | Loader.cpp(5곳) | 사용자 코드 리뷰 지적을 반영 |
| 11-11 | 사용 중인 셰이더를 `PerObject` push constant(World + MaterialFactors, 128B)로 전환 | VsSimple, VsShadow, VsSkybox, VsTexture, PsColor, PsSkybox | push constant 방식과 BasicWithShadow 적용은 사용자가 먼저 함. AI는 나머지를 같은 형태로 맞춤 |
| 11-11 | Floor 포워드 조명용 `PsColorWithShadow` 추가. Color 매핑을 VsBasicWithShadow + PsColorWithShadow로 변경 | PsColorWithShadow.hlsl, 등록 3곳, ResourceManager 매핑 | 별도 셰이더로 만든다는 방향과 이름은 사용자 결정. 선택지 정리는 AI |
| 11-12 | `[[vk::binding]]`이 달린 선언에서 중복 `: register(...)` 제거 (수정, 12개 파일 27곳) | PsBasicWithShadow(MRT), PsColorMRT, PsDeferred, PsSkybox(MRT), PsTexture(MRT), VsShadow, VsSimple, VsSkybox, VsTexture | 제거 시점은 사용자 결정(코드 정리 때 일괄) |
| 11-28 | 프로젝트 구조 정비 (폴더 이동, 출력 폴더 지정, 셰이더 bat 인자화, 코드 내 에셋·셰이더 경로 수정) | sln, vcxproj, Tools/compileShaders.bat, ResourceManager.cpp, Loader.cpp, Application.cpp, ModelImporter.cpp | 구조는 사용자가 설계 담당 모델과 결정 |
| | Copy File 적용 (mimalloc DLL 구성별 복사, EngineAssets 복사) | vcxproj, vcxproj.filters | 방식은 사용자 결정 |
| | 실행 경로 정비 (작업 디렉터리를 OutDir로, Clean 시 출력 폴더 정리, 필터 파일 XML 깨짐 수정) | vcxproj, vcxproj.filters | |
| 11-29 | 프로젝트 이름 변경 (ModelViewerDx11 → ModelViewer) | sln, vcxproj, vcxproj.filters, ModelViewer.cpp/.h/.rc/.ico, Resource.h, Window.cpp | 범위는 사용자 결정. .rc의 메뉴 리소스 이름과 정보 대화상자 문자열은 제외 |
| 12-02 | ImGui 프래그먼트 셰이더 대체용 `PsImGui` 추가 (신규): 정점 색과 텍스처를 곱한 값을 sRGB에서 선형으로 바꿔 출력, bat 목록에 등록 | Shaders/PsImGui.hlsl, Tools/compileShaders.bat | `CustomShaderFragCreateInfo`로 재정의하는 방식과 HLSL 사용은 사용자 결정. 연결은 사용자가 함 |
