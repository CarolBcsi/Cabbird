# Cabbird Agent 协作约定

本文件是面向所有 AI 编码 Agent 的协作约定，遵循通用的 `AGENTS.md` 规范。多数 Agent
（Codex、Claude Code、Cursor、Gemini CLI 等）会自动读取层级中的 `AGENTS.md`；不自动加载的
Agent 请在会话开始时手动引用本文件。它是仓库唯一的自动加载入口，`.agents/` 仅存放由本文件
显式引用的项目资料，不依赖目录自动发现。

在修改源码、构建、Profile、部署或发布资料前，先阅读本文件。它补充产品文档，不能覆盖
更高优先级的平台指令或用户请求。

## 每次开始工作的前提

**强制复用检查** 每次做任何功能前，必须重读指导书并先查其他插件和共享代码。用户原话“很多插件功能是可以复用的，可以拿来直接用的，也不用自己盲写”。按实际入口、数据来源、回调顺序、日服合同和冲突逐项比对，优先复用已验证实现或提取共享逻辑，确实没有合适实现时再补写，说明复用范围、不能照搬的原因和验证结果。禁止跨插件直接读私有状态、抢占另一个插件的独占回调或绕过公开服务。

- **每做一件事前都要读指导书并核对做法。** 接手时整套读完。每个子任务开始前重读对应指导书条款，核实目标、禁项、证据、验证及交付路径。处理中收到用户要求、澄清或纠正时，立即写入适用的指导文件和当前工作日志，再依照更新后的条款执行。每项完成后回到指导书逐条对照结果，同步记录改动、实际证据、未通过或尚未验证内容和下一步。不能只留在聊天、记忆或最终回复里，也不能等到结束再一次补记。若新旧要求冲突，明确标注生效范围和被替代的旧规则。

- 先完整阅读本文件、`.agents/integration-requirements.md`、`.agents/architecture.md`、`.agents/tooling.md`、`.agents/game-dump-guide.md` 和 `.temp/NEW-CHAT-START.md` 最上方最新快照。继续任务、收到新要求或变更工作范围时先回看对应章节，按现行要求执行，边做边记。
- **生产功能统一使用原生 C++。** 上游主线、所有状态 PR、旧实现和本地改动同样适用。禁止使用 Lua 等脚本实现业务、将脚本内嵌到 C++ 再交给解释器、附带脚本模块或引擎、保留脚本执行入口或脚本后备。逐项保留功能和数据源，以日服合同重新实现。既要查源代码和编译边界，也要查 DLL、资源、常用包和发布预演。原始历史留在 Git，不能把历史脚本重新复制到工作树或交付包。
- 游戏原有对象的类型名、字段名、数据表、资源名不是脚本实现。按日服实际合同从 C++ 访问游戏已有数据，不能用名称替换、删除数据来源来伪装合规。仓库构建、离线核验、配置迁移工具按工具指南使用，不能作为运行时业务路径。

## 信息来源

- `README.md`：项目概览、已支持能力与快速上手。
- `docs/user-guide/`：面向使用者的安装、配置、内建插件与诊断文档。
- `docs/developer-guide/`：从源码构建、架构概览、插件开发与贡献流程。
- `docs/api-reference/`：完整的纯 C ABI v1 契约。
- `.agents/architecture.md`：实现时使用的模块归属、依赖和线程边界速查。
- `.agents/tooling.md`：构建、测试、发布和实时进程工具的命令与权限规则。
- `.agents/game-dump-guide.md`：日服 IL2CPP metadata 解密、dump、版本比对与插件适配核验流程。
- `.agents/integration-requirements.md`：用户的上游整合、日服适配、本地部署与发布要求。每次开始 Cabbird 任务时阅读，并按当前任务核对适用项；其中的历史状态不是完成证明。
- `CMakePresets.json`：主仓库唯一受支持的构建配置。

`.build/`、`data/`、`runtime/` 都是本机或生成状态，不能作为源码输入。不要修改生成的
CMake 文件、构建产物或正在运行的游戏文件来掩盖源码问题。

## 必经交付流程

所有在用插件均按热加载交付。用户在游戏中测试时，构建并核对受影响插件，直接同步常用包，检查宿主换代、日志和真实存档，不关闭游戏、不保留回滚副本。插件包一致、热加载生效、玩家实测三者分别记录。旧版无服区的奇波日报按用户要求退役，禁止重新导入或打包，保留按服区、角色分开的新日报。

**用户原话（持续执行）** “请把主人提到的所有的话，每时每刻都写到里面去，OK，知道吗？” 每项任务开始前重读适用指导书。用户提出的每条要求、纠正、判断依据和实际执行结果随工作实时写入对应指导书与最新交接日志，保留关键原话，记录时间、证据、缺口和后续动作；不写口令、令牌或个人资料。

**个人开发只向主分支提交，上游插件 PR 单独适配** 用户于 2026-12-27 明确更新。所有本地开发和发布先提交到已有 main，普通快进推送 origin/main，不另建开发或发布分支。备份分支仍仅按用户要求建立。向上游发布插件时，必须从最新 upstream/main 新建独立 PR 分支，在干净工作树中只移植 main 上的目标插件及必要依赖，按上游身份、宿主和 SDK 适配，验证可合并性、构建和独立安装包，再推送至自己仓库的该 PR 分支并向上游 main 提 PR。禁止把整个个人分叉带给上游。这是对全文及旧交接中禁止 PR 分支、只推 main 规则的明确例外。

**功能完整性（用户再次强调，强制）：上游全部适用功能必须保留，同时保留本地独有功能。发现上游实现存在逻辑错误、可能产生副作用或不符合日服合同，应修复实现并验证，不能以此为由删除能力、隐藏入口、停用功能，或将自动流程永久改成人工操作。实现方式可以调整，用户能够完成的操作及功能范围不得缩减。未补齐的功能必须明确列为缺项并继续处理，不能用编译、包校验或发布成功代替功能完整性验收。**

上游整合的固定顺序是：按功能核对合并差异与本地独有能力 → 用当前配对的日服 dump 和相关解包资源确认类型、调用合同及资源匹配 → 完成原生日服适配 → 在保留功能与数据来源的前提下优化 → 对适配及优化后的最终源码再次验证。无资源依赖的功能须有源码依据，不强行制造资源匹配结论；声明存在也不等于行为已通过。本次按用户要求扩大到全部插件和功能，追查最近几轮合并与冲突处理；后续每轮检查当次合并及共享边界的实际影响范围，除非用户另行要求全量检查。证据、缺项和验证层级按 .agents/integration-requirements.md 记录，未核对项不得标为完成。

1. 开始前执行 `git status --short --branch`，保留与当前任务无关的已修改和未跟踪文件。
2. 编辑前确定功能所属模块和公开边界。以最小改动完成需求，不夹带无关重构或格式化。
3. 优化和游戏适配必须保持已有功能、数据来源及用户可见行为；修改前确认现状与影响边界，修改后用可观察证据验证原功能仍可用。游戏版本或上游更新后，按 `.agents/integration-requirements.md` 的插件清单逐项核对；不得用“能编译”代替插件功能验证，也不得把未做的游戏内验证描述为已通过。
4. 行为变化必须在所属层补充或更新验证。验证范围以实际改动和依赖关系为准：构建直接受影响的
   target，运行对应的单元、契约或集成验证；仅在跨共享模块边界、修改构建图/公开 ABI/发布打包，
   或用户明确要求时扩大范围。不得仅因改动属于 Runtime、Launcher、CMake 或工具等类别就默认扩大
   验证范围。具体命令见 `.agents/tooling.md`。
5. 完成前执行 `git diff --check`，检查暂存差异，并说明实际执行的验证或未执行原因。插件版本、身份或署名变动时核对源码入口 descriptor 与 manifest 的 id/name/version/author，不能只更新 manifest；离线包校验不执行 DLL 握手，也不能替代功能验证。
   保留原作者及其命名空间；本分支实际修改或原生移植的插件在原署名后注明 CarolBicsi（GitHub 账号 CarolBcsi）。组合插件按组件保留作者与贡献来源，核对用户指南、NOTICE 和实际安装包，不能只写合并者或把未采用的 PR 记为已合入。
6. `.local/` 保存本机私有代码与输入，`.temp/` 保存临时 fixture 和验证产物；两者中的源码、测试代码和构建脚本禁止暂存、提交或通过
   `git add -f` 强制加入。需要纳入版本控制的实现必须移到受版本管理的模块目录。
7. 用户要求整合后提交时，先逐项确认源码与必要指导文档，再构建所有受影响插件；插件源码或包资源变化时，把构建生成的 DLL、manifest、locales、profile、assets 同步到常用测试包并核对，不复制仓库外或旧构建目录中的 DLL。提交只包含明确的项目文件；推送前核对目标分支远端头并采用普通 fast-forward push。个人主线先收录通用修复，上游插件的移植与适配按本节独立 PR 分支规则执行。
8. “整合/合并上游”必须让最新 `upstream/main` 成为目标分支 Git 历史中的祖先；仅 cherry-pick 同功能、比较源码或把提交推到 `origin` 都不能称为上游已合并。合并后用 `git merge-base --is-ancestor upstream/main <目标分支>`、`git rev-list --left-right --count upstream/main...<目标分支>` 和远端 PR 状态验证并如实报告；上游专有提交计数不为 0 时不得宣称上游整合完成或为该整合任务发 Release。对上游已覆盖/重复的功能也要保留真实合并关系并审阅冲突，禁止 `merge -s ours` 等整树忽略上游内容的做法。
   上游跟踪范围还包括 `upstream` 仓库中所有有代码更新的 Pull Request，不限于 `OPEN` 状态。每次续接必须刷新并列出 Open、Closed、Merged PR 的最新 head，按 head 与当前分支的祖先关系、提交差异和文件 diff 逐项比较。未进入 `upstream/main` 的 PR 不能被主线祖先检查掩盖，必须在保留本地功能、架构边界、日服合同、许可和署名的前提下逐项决定真实 merge、选择性原生移植或明确排除，并记录理由、缺项和验证结果。PR head 有新代码时不得沿用旧审查结论；没有代码变化的 PR 也要记录为已核对。仅主线 fetch、仅检查开放 PR 或仅比较提交标题都不满足本条。

工作过程中随时把用户新要求、决定、已做改动、可验证效果、未完成项和下一步写入对应指导书及 `.temp/NEW-CHAT-START.md` 顶部工作日志，不等到交接时补记。新要求优先，历史快照不能覆盖当前规则。

每次任务中发现可复用的新操作、工具或路径变更、提交/部署状态变化时，及时更新对应指导文件：通用规则留在本文件，整合取舍与进度写入 `.agents/integration-requirements.md`，构建/部署/发布命令写入 `.agents/tooling.md`，dump 与解包证据路径和操作写入 `.agents/game-dump-guide.md`。只更新实际变化，保留必要限制和下一步入口，不另建重复指南，不把未执行步骤记成完成。结束前核对这些文档与实际源码、产物及远端状态一致。

提交不是每项修改的必需步骤。只有用户或任务流程明确要求提交时才创建 Git commit；需要提交时，
使用 Conventional Commit 风格，例如 `fix(plugin): drain callbacks before unload`、
`build(cmake): unify the local preset entry point`。只暂存明确文件，禁止 `git add -A`；不要改写
他人的提交，也不要用 `reset --hard` 或强制 checkout 隐藏工作。

除非用户明确要求，不生成额外的审计记录、补丁副本或回滚脚本；验证结果直接在任务回复中说明。
禁止生成回滚副本：不要创建 `.bak`、带时间戳的 DLL/manifest 副本或其他回滚文件；热更新直接覆盖运行包，验证结果直接在任务回复中说明。

## 实现与测试纪律

- 所有的 fixture、test、smoke 都放在 `.temp/` 目录，禁止提交，不与 `.local/` 的私有代码混放。
- 禁止过度防御代码。只为已知合同、明确故障模型或可复现问题增加校验；同一事实在同一同步调用中
  不得反复验证，不得为纯假设竞态堆叠状态机、重试、缓存或分支。新增防御分支时，必须能说明它
  防止的具体故障、所属边界以及为何现有边界不能处理。
- 禁止构建自圆其说的测试。测试必须从公开合同或独立观察到的行为出发，并能在实现错误时失败；
  不得复制实现算法、为测试专门开放生产路径，或用与实现相同的假设同时构造夹具和预期结果。
  优先验证用户可见结果、公开 ABI 和真实解析输入，避免只证明 mock 按预设返回 mock 值。
- 实现复杂度应与当前需求成比例。未经需求或证据支持，不提前实现兼容层、未来版本、恢复策略或
  极端场景框架；发现这些代码时应先删除或收敛，再继续叠加功能。

## 架构边界

`RuntimeSession` 是进程级生命周期所有者，`src/app/core_main.cpp` 是生产组合根。
依赖从 Bootstrap 指向 Runtime 抽象，再经由声明接口到平台服务和外部能力。Runtime 内核不能
包含 Unity 或 AzurPromilia 专用头文件，插件不能包含宿主内部头文件，跨线程域工作必须通过 Dispatcher，不能直接
触碰其他组件的所有者。

以下规则不可突破：

- `src/launcher/manual_map.cpp` 负责把 Core 带入进程；DLL 的 `DllMain` 保持极薄，
  不放入配置、Hook、UI、扫描或插件加载。生产装配放在 `src/app/`，在 Loader Lock 外运行。
- `src/runtime/` 负责 Session 状态、停止传播、服务生命周期和 Dispatcher 所有权。部分启动失败时，
  已启动服务也必须按依赖反序停止。
- `src/platform/windows/`、`src/services/`、`src/diagnostics/` 保持游戏无关，不能依赖游戏布局
  或发布游戏专用策略。
- `src/game/unity/` 与 `src/mem/` 负责 Unity Profile、服务注册、IL2CPP 绑定与帧时钟；
  `src/game/azur/` 负责当前具体适配器、游戏快照、控制玩家绑定与 Profile 运行时。UE5 对象模型和 DX12
  后端不属于 Cabbird。新增偏移或签名必须有 Profile、validator 与降级行为，不能硬编码在插件或 UI 中。
- `src/plugin/` 负责 Catalog、包、generation、Scope、热重载和故障隔离。每个插件可见资源都要
  记录在 `PluginScope`，回调不能超出其 generation lease。
- `src/render/dx11/` 与 `src/ui/` 负责 Present/Resize/输入/UI 生命周期。Render 回调不得扫描
  包、加载 DLL、等待生命周期任务或同步执行文件/网络 I/O。
- `include/cabbird/sdk/` 是公开 DLL 边界：仅纯 C ABI、定宽类型、opaque handle、清晰所有权以及
  version/`struct_size` 检查。不得暴露 STL、异常、RTTI 对象、裸 Unity / IL2CPP 对象、`ImGuiContext*` 或内部头文件。
- Core 以手工映射方式运行，映像不能携带 loader-managed 静态 TLS。链接进 `cabbird_core_image` 的代码禁止
  `thread_local`，也禁止会拉入 `_Init_thread_epoch` 的函数级动态初始化局部静态；线程本地状态一律改用
  `include/cabbird/thread_local_value.hpp` 的 FLS 封装，新链接进 Core 的 target 必须登记到
  `cmake/CabbirdCoreImage.cmake` 的 `CABBIRD_MANUAL_MAP_TLS_FREE_TARGETS`，并确认构建出的核心映像没有 `.tls` 段、
  TLS 目录为空。

完整的模块、线程和变更影响图见 `.agents/architecture.md`。

## 从玩家角度验证界面排版（强制）

在用插件必须逐页核对汇总、明细与实际数据是否一致。对成千上万条记录，验证按类汇总、分页首尾、长统计换行和窄窗操作。检查关闭窗口、重新打开和切换场景的状态，分别记录窗口隐藏、功能关闭与插件卸载。涉及黑屏或整机重启时优先查已有日志和转储，暂停高风险复现。

启动器（含 MOD 目录和下载详情）、宿主和在用插件按玩家完成实际任务的路径检查。逐页、逐标签、逐弹窗列出入口，打开详情、设置和结果区。测试空态、常用量、接近真实上限的大量数据和长名称、长路径、长提示、长列表，覆盖不同窗口宽度、缩放和语言。检查主操作能否找到、首尾能否到达、列表与详情能否独立滚动、表头和行是否对齐、窄窗能否换行、是否重叠截断、横向溢出、跳动、遮挡或因内容过长难以操作。独立 HUD、叠加层、快捷入口和外部页面按各自交互检查。

每项界面验证都要区分屏幕分辨率、窗口尺寸和 DPI/文字缩放，检查低分辨率、常见桌面和高分辨率下的实际展示。用虚构数据走真实功能入口，覆盖查找、筛选、选择、提交、反馈、返回等适用步骤，检查初次使用能否辨认当前状态、下一步、误操作恢复路径和常用操作距离。优先合并重复操作、简化主路径和按需展开低频细节，保留必要确认和完整功能。测试不读写用户配置、不触发真实游戏操作、消费或对外发送。

按本轮用户要求检查全部在用插件，后续每次界面或共享布局修改都按影响范围复查。优先用真实页面和实际渲染路径离屏输出并目视检查，配合交互、边界和滚动数据。修复问题后用相同数据复测。记录已覆盖页面、样本规模、限制和未验证场景。源码检查、注册成功、默认空页面、编译或包校验均不能代替高数据量排版验收。无独立界面的功能说明其实际入口。归档独立包只保留代码，不为排版复查重新注册、编译或安装。实机效果由用户验收。

## 界面文案与信息密度（强制）

禁止在插件和宿主界面中添加无意义的静态描述文本，包括常驻用途介绍、实现细节、重复标题、
无操作价值的底部说明，以及“已连接”“正常运行”“正在等待”等占位提示。
静态文本必须直接帮助用户完成当前操作；按钮、字段、分类等必要标签应简短、明确。
诊断信息和失败原因写入日志；只有用户当前需要处理的错误才在对应操作处提示。
新增或审查界面时必须删除这类冗余文案，不能用说明文字掩盖交互、布局或功能问题。

验收必须逐个任务、逐个控件检查显示内容与操作逻辑，不能靠一张全页图、控件未溢出或回调成功下结论。假定首次使用的玩家没有开发知识，不知道内部编号与缩写，参照大型游戏和成熟桌面工具的常用交互。未读说明能否找到入口、看懂对象、单位与范围、分清当前选择和下一步、预判操作后果、取消误操作、根据反馈确认结果、关闭重开核实状态，都要实际走一遍。发现一处显示错误，同类入口与输入分支一起搜查，不能只测最简单的成功样例。未命中、不可操作、空数据、超长或极多数据与实际结果名称同样是验收项。

快捷键的选择、录入、回显、查找和重新加载都要让玩家能照着实物按键操作。启动器、宿主、全部在用插件及独立点位/功能绑定共用可读键名规则，显示真实键帽、鼠标按钮或本地化名称和完整组合键，区分数字行与小键盘、方向和导航键。禁止将虚拟键码、扫描码、“按键 9”“按键 20”或十六进制编号当作名称。未知键给可操作的提示，保留原绑定，不猜测键名、不擅自改键。用真实录入路径和已有配置验证 Tab、Caps Lock、标点、侧键、组合键等，覆盖清空、取消、重载、不同语言和窄窗。

## 插件文案与本地化（强制）

每个插件都必须走 i18n。新增插件、修改插件文案、审查插件 PR 时按下面执行；接口与目录格式以
`docs/api-reference/platform-services.md` 为准。

- **禁止中文句号**：宿主、插件和示例的所有 i18n 文案禁止使用中文句号 `。`，句中和句末均不得保留。
- **每个插件都要有本地化路径**：带任何用户可见文本的插件，包目录里必须有 `locales/zh-CN.json`
  （`schemaVersion: 1`、`locale: "zh-CN"`、`messages`），并在 `manifest.json` 的 `services` 声明
  `{"id": "cabbird.localization", "minVersion": 1}`（capability 仍是共用的 `ui`）。没有 UI 的纯诊断
  插件可以不带目录，但同样禁止任何中文字符串字面量。
- **不许硬编码文案**：所有用户可见文本经 `cabbird.localization` 取，C++ 用 SDK 的
  `cabbird::sdk::Localizer`（`include/cabbird/sdk/localization.hpp`）；C++ 字面量一律写成英文回退，
  中文只存在于 `locales/<locale>.json`。中文注释可以保留，受约束的只有字符串字面量。
- **manifest 交英文回退**：`name` / `description` 写英文，中文显示名放目录的 `window.title`、中文简介
  放 `plugin.description`——宿主用这两个 key 渲染管理界面，缺失时才回退到 manifest。
- **单一 Localizer 来源**：在 `Load(host, …)` 里从 host 查一次并保存，不得新增第二个实例，也不得在
  静态初始化阶段调用本地化服务；语言在进程内固定，文案可以在产生它的位置解析。
- **占位符必须与英文回退逐字对齐**：只允许 `{0}`..`{7}`，字面花括号写 `{{` / `}}`；集合不一致时宿主
  静默回退英文，不报错——所以 `+` 拼接数值一律改成 `Format` 加 `{N}`。
- **目录整体生效**：任何一条不合规（key 字符集/长度、空消息、花括号未转义）都会让整个目录失效、该插件
  全部回退英文。改完必须整体校验 key 覆盖、占位符掩码、残留中文字面量、manifest 回退语言——统一用
  `pwsh -NoProfile -File tools/check_plugin_i18n.ps1 -Plugin <名字>`（省略 `-Plugin` 则检查全部插件），
  它必须全绿。
- **游戏数据不是文案**：Unity 类型名、字段名、游戏对话框原文、外部格式的原始标识（如 MMD 骨骼/表情名）必须与
  运行时数据逐字匹配，不参与本地化；保持原样或写成 `\uXXXX` 转义，并就地注明它是数据。判断标准是
  「改变它会不会破坏匹配」。
- **打包时机**：`cabbird_add_plugin` 统一同步 manifest 与 `locales/`、`assets/`、`profile/`。
  包数据修改后重建对应插件 target；源文件删除时也必须从构建包和安装包同步移除，不自行复制 DLL 掩盖问题。

## 插件配置持久化（强制）

插件中由用户调整的设置（开关、数值、尺寸、筛选等）必须通过宿主 `cabbird.config` 服务持久化：
声明 `configuration` capability 和服务依赖，注册 schema，加载时恢复，修改后在 Worker 保存，停止时保存尚未落盘的改动。
禁止仅保存在内存中或在 Game/Render 回调中执行配置文件 I/O；临时运行状态和游戏对象句柄不属于持久化设置。

## 内建插件注册

组合插件与归档规则（2026-12-27 用户更新，覆盖旧的原版同包要求）：

- 所有服装、衣柜、宿舍外观、模型替换、部件显隐、材质和透明度的上游代码、PR、修复与适配只移植到 `plugins/AppearanceSuite/` 五合一。保留 AppearanceTools、SpecialDormOutfit、DormOutfit、ModelSwap、PartsHide 源码与署名作为对照，独立原版不再构建、安装或发布。可以复用未改动的基线源码和资源，新增实现归 Suite。
- 所有奇波放生、仓库保护、奇波家园库存、定位、锁定和导出改进只进 `plugins/KiboReleaseSuite/` 二合一。保留 KiboRelease 和 HomeInventory 源码，停发原包。不要误归档 HomeKiboPlanner、HomeAutomation 或其他独立功能。
- SS_AutoMill、SS_Capture 和 PlayerCoords 也只留源码，分别由 HomeAutomation、RouteCapture 和 PlayerTeleport 接续。常用包、预览和后续发布包均不得带上述十个旧包。原开发者插件 LuaConsole 同样只留源码，不再登记或交付脚本执行入口。只清理核对过名称、ID、路径和内容的旧插件包。按本次明确授权可清理这些退役插件在常用包的专属旧数据及启用记录，保留组合版、在用设置、个人日报、缓存、日志和其他文件。整合主线和 PR 时不得让原版复活。清单和验证见 `.agents/integration-requirements.md`。

内建插件构建信息统一写在 `cmake/CabbirdBuiltinPlugins.cmake` 的
`if(CABBIRD_BUILD_BUILTIN_PLUGINS)` 块内，由根 `CMakeLists.txt` 编排。
插件目录里不放自己的 `CMakeLists.txt`；SDK 独立消费者通过 `find_package(CabbirdSDK)` 使用助手。

新增插件只登记一次 `cabbird_add_plugin(<target> SOURCES … MANIFEST … PACKAGE_NAME …)`，
再按实际需要追加依赖库或编译设置。插件包镜像、安装、预览清单与符号清单由同一份 target 元数据派生，
禁止重新引入多份插件名称列表和专属复制规则。仅开发者可见的功能使用 manifest 的 `audience: developer`。
测试插件和验证夹具只放 `.temp/`，不得注册到生产构建、CI 或发布包。

## Profile 与游戏兼容数据（强制）

采用「Profile 保存兼容数据，宿主统一加载，适配器校验后使用」的设计。
当前 Unity 方法资料分别位于 `profiles/cn/unity-build-profiles.json`、
`profiles/global/unity-build-profiles.json` 与 `profiles/jp/unity-build-profiles.json`，解析与解析结果校验由
`UnityBuildProfile` 负责，活动证据由 `UnityProfileRuntime` 发布。构建 ID 用于说明资料来源，
RVA 路线必须验证实际入口字节，禁止仅凭版本字符串相信地址。

- **插件兼容资料只有一个入口**：凡自行使用扫描签名、RVA、入口字节、固定游戏字段偏移、虚表槽位、
  记录尺寸或步长的插件，必须统一通过 `compatibility.profile.json` 入口读取；客户端专用资料放在
  `profile/cn/compatibility.profile.json`、`profile/global/compatibility.profile.json` 与
  `profile/jp/compatibility.profile.json`，宿主依据已验证的活动 Profile
  选择，客户端无关资料可直接放在 `profile/compatibility.profile.json`。同一插件的全部能力共用每个客户端的
  这一份文件，禁止另建 `replay.profile.json` 等功能专用兼容文件。仅消费宿主服务或经完整名称、类型、
  尺寸校验的运行时元数据、且没有自带固定兼容数据的插件，不创建空 Profile，也不复制宿主的兼容资料。
- **signature / offset 只能放在 Profile**：扫描签名、入口字节、相对调用位置、游戏对象字段偏移、
  虚表槽位、版本相关的记录尺寸和步长等兼容数据，禁止硬编码在 `.cpp` / `.hpp`、宏、
  `constexpr` 数组或嵌入的 JSON 中。优先使用经名称、类型和尺寸校验的 IL2CPP 元数据。
- **Profile 必须参与实际执行**：将数据解析成具名布局快照，后续读写和 Hook 使用该快照；
  禁止只在 JSON 声明偏移，实际仍用字面量。缺项、解析失败或签名失配后停止相关功能，禁止猜测默认布局。
- **仅在 Lifecycle / Worker 加载资料**，Game / Render 只读取准备好的快照。资料加载失败时发布具体原因，
  插件通过 `UNAVAILABLE` 降级。游戏对象访问和 IL2CPP 调用仍必须在 Game 域。
- **多版本资料保留已支持候选**；通过运行时元数据与入口校验确认兼容性，不移植 UE5 专用符号或布局。
- **代码保留实现合同与校验**：调用 ABI、`sizeof` / `offsetof`、指令解码规则、范围、对齐、字段重叠、
  反射类型和对象生命周期校验属于代码，不得为配置化而删除；禁止保留游戏偏移的第二份数值副本。
- 插件随包兼容数据放在 manifest 同级的 `profile/`，由统一打包助手同步。通过宿主 `cabbird.profile`
  与 `cabbird.json` 读取并校验统一 `schemas/plugin-profile.schema.json`，C++ 使用公开 SDK `profile.hpp`，
  不自行打开 Profile 文件或复制 JSON 解析逻辑。Profile 返回当前 generation 的不可变包快照。
- 已知 RVA 候选用 `ResolveProfileSymbolRva` 校验真实入口字节；可靠扫描候选用 `ResolveProfileSymbol`。
  缺少权威入口字节时，使用只读 `cabbird.unity.metadata` 在 Game 域验证唯一方法形状和实际入口，
  禁止猜字节、复制内部 MethodInfo 布局或退回未经验证的裸 RVA。
- Profile 是发布兼容资料；用户可写设置走 `cabbird.config` / `plugin-state`，不写回 Profile。
- 修改插件兼容资料、读取路径或签名时，运行 `pwsh -NoProfile -File tools/check_plugin_profiles.ps1`
  （可用 `-Plugin <名字>` 缩小范围），并构建受影响插件；删除旧文件后确认构建包与安装包同步移除。

## 构建与测试约定

主仓库统一使用 `windows-vs2022` 配置预设与 `windows-relwithdebinfo` 构建预设。
`build.cmd` 只是 CI 同一命令序列的便捷包装。禁止新建临时 NMake、Ninja、`build/` 或按阶段命名的
主构建树。默认构建只产出发布组件所需的 target；既有独立平台预览通过 `build.cmd fixtures` 显式开启。
新增 fixture / test / smoke 一律放 `.temp/`，不能成为生产源码、默认构建或 CI 的依赖。精确命令与产物路径见
`.agents/tooling.md`。

## 冗余清理约定

清理冗余时：
删除必须有调用图或链接级证据，不能仅凭“看起来没用”移除公开合同、schema getter、Retry API、
旧 ABI table accessor 或测试专用 parser；集中安全原语后，reparse、原子性、超时、rollback 与
quarantine 测试不得弱化；ABI `struct_size`/version 检查、PluginScope generation/lease/ledger、
ABI/线程/回调最外层 `catch (...)`、Dispatcher 锁外销毁 callback 等属于有意设计，不得为缩减行数删除。

## 实时目标与数据安全

实时进程工具只用于明确的诊断任务，不能作为日常验证。`cabbird-cli write`、`patch`、`protect`、
`alloc`、`free` 会修改其他进程，必须得到用户明确授权，并且目标只能是自有测试进程。Profile
重扫和实体扫描即使以读取为主，也需要明确请求和活动 Profile 上下文。后台 tracker 必须在
结束前使用配套 stop 脚本停止。日志、dump、Profile 数据和诊断包都可能含敏感信息，分享前必须审查
并脱敏。

## 快速导航

| 目标 | 首先阅读 |
| --- | --- |
| Runtime 启动与生命周期 | `src/app/core_main.cpp`、`src/launcher/manual_map.cpp`、`src/runtime/runtime_session.cpp` |
| 服务与所有权 | `src/runtime/service_graph.cpp`、`src/runtime/runtime_dispatchers.cpp` |
| 插件 ABI 与热重载 | `include/cabbird/sdk/`、`src/plugin/`、`examples/` |
| 插件文案与本地化 | `include/cabbird/sdk/localization.hpp`、`plugins/*/locales/`、`tools/check_plugin_i18n.ps1` |
| Unity / IL2CPP 兼容 | `src/game/unity/`、`src/game/azur/`、`src/mem/`、`profiles/` |
| 渲染与 UI | `src/render/dx11/`、`src/ui/` |
| 验证与发布门禁 | `CMakeLists.txt`、`.agents/tooling.md` |
