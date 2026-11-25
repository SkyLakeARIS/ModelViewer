# ModelViewer 설계 기록

- 기준: 2026-11-24, 코드 HEAD b5bda63(dev)
- 출처: Claude 작업 노트에서 설계 논의·결정만 클래스별로 옮김. 결정은 모두 사용자가 한 것
- 표기: 결정란의 "미결"은 아직 정하지 않은 것, "(AI)"는 AI가 짚은 점

---

## 셰이더 바인딩 / DescriptorLayout

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 10/29 | 셰이더마다 layout·pool·set이 따로 생기고, 셰이더를 추가할 때마다 표·switch·HLSL을 같이 고쳐야 함 | set 0 = 프레임 공용, set 1 = 물체별(텍스처 등). set 1을 모든 셰이더 공용 레이아웃 하나로 묶는 안은 기각(셰이더마다 리소스가 다름). 디퍼드 리소스 배치는 보류 |
| 10/29 | 레이아웃 원본을 엔진 코드에 둘지, 셰이더 리플렉션에 둘지 | 미결. 지금은 손으로 구성, 리플렉션 자동화는 보류 카드 |
| 11/01 | 작업본이 엉켜서 단계 진행이 안 됨 | 공용 set 0 정의 하나 + 모든 셰이더 push constant 범위 동일 + set 1 셰이더별로 먼저 정리 |
| 11/02 | set 1에 텍스처·샘플러를 같은 space로 두면 DXC가 둘 다 binding 0으로 매핑해 충돌 | 바인딩은 셰이더에서 `[[vk::binding(n, set)]]`로 직접 지정 (set 0 = {1 UBO, 2 섀도맵, 3 섀도 샘플러}, set 1 = {7 이미지, 13 샘플러}) |
| 11/09 | 섀도맵을 어느 set에 둘지 | set 0(프레임 공용). 섀도 셰이더는 그 binding을 참조하지 않음 |

## Push Constant

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 10/29 | 물체별 World 행렬·머티리얼 값을 CB로 넘기면 set이 늘어남 | push constant = World 행렬 + 퐁 팩터 = 128B(Vulkan 최소 보장), VS·FS 공용, 모든 PipelineLayout 같은 범위 |

## DescriptorAllocator / DescriptorSet

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 10/31 | DescriptorSet을 누가 만들고 누가 지우는지 | Allocator가 생성·소유·파괴. 생성은 passkey로 Allocator만 가능. 물체는 포인터만 받아 쓰고, 다 쓰면 Allocator에 반납 요청 |
| 10/31 | pool이 가득 차면 | 고정 크기 pool을 여러 개 두고, 부족하면 추가 |
| 11/05 | DescriptorSet도 지연삭제 대상 범주에 넣을지 | 넣지 않음. set은 pool에 종속(pool을 지우면 같이 사라짐) |
| 11/15 | 반납한 set 재사용 | 반납 즉시 FreeSets에 넣고 같은 레이아웃이면 재사용. 반납 호출 시점은 지연삭제가 보장. pool 리셋·제거는 미구현 |

## Uniform 갱신 (UniformWriteInfo)

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 10/29 | 물체별 uniform 처리 방식 | 물체 × in-flight 수만큼 set + 통합 UBO 하나에서 영역을 나눠 줌. dynamic UBO는 쓰지 않음. 영역 offset은 minUniformBufferOffsetAlignment 배수(AI) |
| 11/07 | 물체가 현재 frameIndex를 알아야 하는가 | 물체는 frameIndex를 모름. 인자로 넘기기는 시그니처 오염이라 기각, FrameContext static은 멀티 창일 때 index 충돌 우려로 기각. 물체는 {대상 set, 데이터, 범위}만 넘기고 Renderer가 현재 슬롯을 고름 |
| 11/07 | 요청 구조체 이름 | UniformWriteInfo |

## ResourceManager

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/01 | 공유 리소스를 어디에 둘지 | 텍스처·셰이더·샘플러·파이프라인·통합 VB/IB(앞으로 통합 UBO)는 전부 RM이 소유하고 해시로 조회 |
| 11/01 | 셰이더를 바꾸면 set을 다시 만들 수 있는가 | 못 함(레이아웃에 binding별 역할 정보가 없고, 새 셰이더가 요구하는 리소스를 물체가 안 가질 수 있음). 셰이더는 로드 시 고정, 리소스 교체는 당분간 미지원 |
| 11/17 | RefCount: Get할 때 참조를 올리면 Add/Remove 짝이 안 맞음 | Add/Remove만 셈. Get(TryGet)은 참조를 잡지 않는 빌림 조회. Add는 생성 정보를 받는 get-or-create(텍스처: 해시+경로, 파이프라인: 상태 조합). 스마트 포인터는 안 씀 |
| 11/17 | 파이프라인 생성을 Renderer가 하고 있음 | ResourceManager로 옮김 |
| 11/17 | 텍스처 해시를 바깥(임포터)에서 계산함 | RM 안에서 계산하도록 옮길 예정. 로드 실패 시 0 반환, 기본 텍스처가 생기면 기본 텍스처 해시 반환 |

## VkHelper

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/17 | 파이프라인 생성에 필요한 어태치먼트 포맷(스왑체인·depth·섀도맵)을 어디서 얻을지 | VkHelper에 둠. 창은 하나만 쓴다는 전제 |
| 11/17 | VkHelper가 잡동사니 보관소가 되어 감 | 미결. 상태값과 유틸 분리는 나중 선택지로 남김 |

## PipelineBuilder

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/03 | 서브메시가 패스별로 다른 파이프라인을 써야 함 | SubMesh가 `unordered_map<eRenderPass, HashID>`로 패스별 파이프라인 해시를 가짐. 해시는 PeekPipelineHash로 미리 계산 후 캐시 조회 |
| 11/17 | 파이프라인 생성에 해상도가 필요한가 | 필요 없음. viewport·scissor는 동적 상태라 개수(1)만 넘김 |

## Buffer

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/01 | VkBuffer는 크기를 못 바꿔서, 새로 만들면 set을 다시 기록해야 함 | 미결. 대안으로 resize 대신 버퍼(청크) 추가 + 영역 정보에 버퍼 인덱스 포함을 검토 |
| 11/17 | 공유 데이터를 지울 때 짝 | 데이터마다 RefCount. 0이 될 때만 free 목록에 넣고 인접 구간 병합. 새 데이터는 free 구간 best-fit 후 없으면 커서 뒤 |
| 11/23 | 끝 데이터를 지워도 커서가 안 돌아와 구멍이 남음 | 지운 구간 끝이 커서면 커서를 당김. 커서 바로 앞 free 구간까지는 안 합쳐짐(AI) |

## Texture / Image

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/05 | 큐브맵 DDS를 읽을 방법 | 당장은 예전 DirectXTex 경로로 임시 처리, 이미지 라이브러리 교체는 나중 |
| 11/05 | 텍스처 컨테이너 포맷 | 미결(KTX2 vs DDS). 자료 읽고 다시 논의. KTX2로 가면 굽는 툴을 먼저 만들기 |
| 11/24 | 렌더타겟(depth·섀도맵)이 Image와 뷰를 따로 들고 있음. 렌더링 어태치먼트도 뷰가 필요함 | 방향(미확정): 새 RenderTarget 클래스나 Texture 확장보다 Image 확장 쪽. Image가 뷰를 소유하고, 이후 스왑체인 재생성·프레임 그래프용으로 생성 정보와 현재 layout·access를 보관 |

## VMA (메모리 할당)

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/24 | allocator를 누가 관리할지. ResourceManager를 거치지 않고 리소스를 만드는 곳이 있음(FrameContext 섀도맵, DescriptorAllocator의 set UBO, Uploader staging) | 방향(미확정): allocator는 Renderer가 만들고, 리소스(Image/Buffer)가 생성 시 allocator를 받아 보관하고 자기 해제에 씀. DescriptorAllocator·FrameContext에는 생성할 때 넘김 |

## ObjectBase / ObjectManager

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/14 | 물체마다 필요한 데이터가 다르고, 그리지 않는 물체와 디버그 데이터도 있음 | ObjectBase 하나로 추상화. Renderable 클래스 없음(그려짐 = 이번 프레임 command를 내는가). 리스트·루프 하나. Update 인자는 공용 구조체. Camera·Light는 Object가 아님. 디버그는 별도 패스, 평소 비활성. 원칙: 가장 단순하게 |
| 11/14 | ObjectBase를 Scene에 둘지 Renderer에 둘지 | Scene. 렌더러는 Object를 모름 |
| 11/21 | 물체 식별자 | 개체 식별자 = 단조 증가 번호(1부터, 0 = 없음), 유형 식별자 = eObjectType. 인덱스+세대 방식은 지금 과함 |
| 11/21 | ID를 바깥에서 세팅하려면 접근 권한이 필요 | ObjectManager::CreateObject를 friend로 지정. 나중에 passkey로 바꿀 예정 |
| 11/21 | Loader와 물체 할당·해제 관계 | 미결 |

## 지연삭제

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/05 | GPU가 아직 쓰는 리소스를 바로 지우면 안 됨 | in-flight 슬롯마다 삭제 목록을 두고, 그 슬롯 fence가 지난 뒤 비움. 삭제 범주는 Image, Texture, Buffer, 물체 + 특수(Pool, 스왑체인 이미지) |
| 11/18 | 리소스 단위로 할지 물체 단위로 할지 | 물체 단위. 리소스 추상화 전이라 리소스별 창구가 많고, 물체가 그걸 다 알 필요가 없음. 물체가 리소스를 들고 있다가 제거 시 RM에 반납 요청 |
| 11/18 | 삭제 목록을 누가 갖는지 | ObjectManager가 in-flight 수만큼 가짐. ObjectManager는 FrameContext 대신 Renderer로 연결 |
| 11/18 | 물체가 아닌 리소스(스왑체인 이미지·Pool 등) 삭제 | 별도 창구로 따로 만들 예정 |
| 11/21 | 반납 루프가 두 벌(프레임 중 반납, 종료 시 전체 반납) | 의도된 구조로 유지 |

## 피킹

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/19 | 물체가 회전하면 월드 AABB가 바뀜 | 물체별 World 역행렬로 점을 로컬로 옮겨 로컬 AABB와 비교 |
| 11/21 | 충돌 검사를 직접 짤지 | 지금은 DirectXCollision(BoundingBox + Intersects) 사용. 컬링이 없어서 레이로 충분. 직접 구현은 고도화 때 |
| 11/21 | 서브메시 AABB 기준이라 빈 공간도 맞음 | 정확한 피킹은 이미지(ID 버퍼) 기반으로 나중에 검토. Sky·Billboard는 지금 제외 |
| 11/21 | 로컬 계산을 유지할지 | 미결. 로직이 간단해지는지 보고 판단 |
| 11/21 | 메시 전체 범위가 없음 | Mesh에 전체 AABB 추가, Mesh의 버퍼 범위는 제거(11/23 완료) |

## Renderer / 그림자 / ImGui

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/09 | 동적 렌더링엔 서브패스 의존성이 없음 | 섀도 패스와 메인 패스 사이에 sync2 이미지 배리어를 직접 넣음. 섀도맵은 depth-only, in-flight 수만큼 |
| 11/22 | ImGui를 메인 패스 안에서 그리면 depth 포맷을 맞춰야 함 | 메인 패스 뒤 별도 UI 패스(같은 커맨드 버퍼, color만 LOAD). NewFrame·Render·RenderDrawData는 Renderer, 위젯 작성은 Application. Win32 메시지 핸들러는 Window::WndProc 맨 앞 |
| 11/22 | ImGui 색이 프로젝트와 다름 | 원인 unorm/srgb 포맷 차이. 수정은 별도 카드 |

## Loader / MeshGenerator

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/05 | MeshGenerator가 BufferManager를 직접 받아 업로드함 | 메시 데이터를 반환만 하고, 업로드는 Loader가 함 |

## 열거형

| 날짜 | 문제점 | 결정 내용 |
|---|---|---|
| 11/05 | 열거형이 자체 모델 포맷에 들어갈 예정이라 세분화가 중요함 | 섀도 여부 → 라이팅 여부로 교체. eDepthStencilState → Depth/Stencil 두 개로 분리. 안 쓰는 열거형·값은 매니저 정리 때 같이 버림. 텍스처 고정 슬롯은 전부 걷어냄. 나머지는 손대지 않음 |
