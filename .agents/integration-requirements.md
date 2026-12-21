# Cabbird 整合与交付要求

此文件整理用户在 Cabbird 任务中提出的持续要求，供后续 Agent **每次开始任务时阅读**。它补充 `AGENTS.md`，不替代当前用户指令、仓库规范或实际验证。历史描述不是当前完成证明；每次须重新检查当前代码、工作树、远端、构建包和游戏版本。不得把“抓取了 PR 引用”“编译成功”或“复制了 DLL”说成“功能、游戏实测或发布全部完成”。

## 1. 整合原则

### 当前任务范围（用户最新指令，优先于下文历史待办）

最新交代：本体、全部新旧 PR、常用包内的五个原版和第六个五合一插件、原生移植、作者、验证及按指导交付。用户自行做游戏内验证；不要取代用户操作游戏，不再排查周期性重载，网络原因没有实证。以下本轮记录优先于所有 12 月 19 日及更早的状态描述。

**外观更新固定规则（取代此前“两个包切换”的临时方案）：** 常用包、CI 和 Release 都同时保留 AppearanceTools、SpecialDormOutfit、DormOutfit、ModelSwap、PartsHide 和第六个 AppearanceSuite，六个独立入口、ID、设置和窗口状态。先在原五个与五合一上完成本次基线，此后**所有相关上游主体、PR、分支修订、游戏适配、优化及新功能只合入 AppearanceSuite**，不继续修改五个对照插件。原版源文件只作基线复用；若新功能需要改变共用实现，把要改的部分移植到五合一目录，单独更新其构建输入与资源。上游再次更新即使已改原路径，也要保留原版基线，将有效差异导入五合一再验证；不能因冻结旧版而漏掉上游更新。每次交付核对五份原版与五合一的入口、资源、配置、署名和切换互斥。

- 按原功能核对五合一：AppearanceTools（衣柜、角色与奇波外观）、SpecialDormOutfit（特殊服装、材质与透明度，包名 SpecialAppearanceandOpacity）、DormOutfit（宿舍穿搭外显）、ModelSwap（模型映射）、PartsHide（按装扮保存部件显隐）。每项检查对应入口、配置与资源，不把显示偏好当作真实持有。安装与导入按 tooling.md 操作，预检不替代宿主互斥。
- 作者核对按原 manifest、源文件、Git 提交及上游 PR 多方确认；不得把提交者一律改写成原作者。本地实际移植或改动保留原作者并注明 CarolBicsi（GitHub CarolBcsi）。核对 manifest、DLL descriptor、包内 NOTICE 及用户指南；同名不同版本分别验。上游 #155/#226 为 ken1882 提交的 Compeador 版，#288 为 qingsiweisan；#281 mayuzumi，#283 Sakuya，#286 KaynXu，#287 CCYellowStar2。宿舍外观含 Sakuya、Lazarites、1pineappleduck 的贡献，部件编辑保留 Nemophila（Seikai005）、AzurLua 贡献者及 horizon8964 的 MIT 声明。
- 不能把查不到数据、入口被永久关闭、按钮占位或只有预览写成移植完成。优先检查官方游戏对象当次登录的真实数据，再与已配对的 JP 表关联，查清所有权、空值、重名、旧版残留与可用边界；先验证行为，再优化并回归。静态档案不是账号进度。原版独立可用与合成版可用必须分别核对。

### 2026-12-21 增量（v1.6.12 源码与本地包）

- 已按功能审阅 upstream/main 3ec8d61 的三个新增提交，以真实 merge 保留上游历史。#293、#295 最终合并内容与前轮已移植 head 一致，保留本地探索领奖、双图独立目标、延迟击败保护、后台限帧与署名，不重复覆盖原生实现。#298 加入 RouteCapture 恢复默认值，保留目标名单、路线/待机点、卡片、命令和独立快捷键，WorkKibo/BossKibo 不显示此入口；RouteCapture 入口与 manifest 升至 0.4.7。
- 开放 #302 d65967a 移植到 plugins/ChiyoTeamAuto，以原生 C++ 的 plan.hpp、rotation.hpp、legacy.hpp、game.hpp 和宿主壳实现九套计划、条件回退、阶级门禁、重复/蓄力/提交帧、联机锁、切人暂停、换波、宠物终结输入、旧 schema1 与未知队伍自动计划。九套计划与原文件逐字节一致，包内计划优先于自定义同编队方案，optional 文件仅从宿主给出的本插件目录读取。没有导入 Lua 或诊断脚本。完整保留 qingsiweisan 和 CarolBicsi 署名。
- 当前 JP 证据沿用 game-dump-guide 的可读配对 dump 和 35107086 表。15 个英雄、59 个显式技能/确认 ID 及 0..6 阶级记录匹配。游戏绑定逐次校验方法、参数和字段形状，不新增裸 RVA/偏移或空 Profile。owned GUID 缺失时阶级与仓库属性保持未知，冷启动的实时属性单独保留来源；不能将未知阶级写为零阶。终结使用 MainPlayer 持有的真实 JointStrikeInputAction，经控制英雄及 CanCastBreakCombine 核对后输入。
- 新插件设置经 cabbird.config 持久化，Lifecycle 初读、Worker 重读计划，Game 仅消费不可变快照。故障暂停不自动重发不确定操作，重新启用和停止清理数值快照。五个原版外观和独立 AppearanceSuite 的源码没有变化，仍同包交付。标准全量构建及最终 ChiyoTeamAuto 重建通过，全量 i18n/Profile、710 个伤害统计 PNG 和 Core 空 TLS 检查通过。轮转 53 项执行/解析检查、373 个动作解析及配置壳 43 项检查通过，#298 默认值 120 项检查通过；前轮 FPS 与双图各 32 项及领奖/拾取回归重新执行通过。
- 干净安装和常用目录 `.build/windows-vs2022/game-package/Cabbird` 均有 61 个内建插件（58 普通、3 开发者），61/61 实际 DLL 入口、版本、名称和署名握手通过，1242 个运行文件与当前构建包逐字节一致。原五个外观及五合一在同包，互斥 ID 对齐。309 个既有配置、状态、嵌套旧目录及额外 AutoMill/Capture/PlayerCoords 文件哈希保持不变，未清理这些用户数据。
- 交付前重新查询 141 个 PR，125 merged、12 closed 未合并、4 open，head 与本轮初查无变化。新功能输入只有 #298 和 #302，#293/#295 仅状态变为 merged，其余沿用前轮逐项结论。30 个来源仓库名字、29 个 API 端点可读，Stars426 与 z1364525045 为同仓库改名，实际沿用 28 个可读仓库；DayDreamerDD/Cabbird-Sec 仍 404。相对前轮只新增 KaynXu 的 reset 与 qingsiweisan 的 adaptive 分支，其他变化为本体和本地交付头。用户自己的 #162–165 均已合并，未重复移植。
- 游戏内未验证，尤其真实技能时序、联机、深渊 GUID、AttributeManager 泛型入口和初始化终结输入动作的可用性仍待用户实测。配置壳夹具的写入端是 ABI 接收端，不能写为宿主真实磁盘持久化已经验证。上一版 v1.6.11 的 Actions 50636900259 现已确认成功；本轮标签与远端状态以本节交付记录及新会话交接的实际检查为准。
- 交付提交 8aaac025 已普通快进推送 origin/main，父提交为 73d1e003 和 3ec8d618，推送后远端祖先检查通过，计数为 0 / 258。v1.6.12 指向同一源码提交，[标签工作流](https://github.com/CarolBcsi/Cabbird/actions/runs/50780878317) 的 build 与 release 均已成功；[main 同提交工作流](https://github.com/CarolBcsi/Cabbird/actions/runs/50780824699) 也成功。纯文档提交 274d985 推送时计数为 0 / 259，后续仅文档记录更新，未移动标签。正式 Release 的 runtime、SDK、tools 三个资产均已上传。游戏内实际功能仍待用户验证。

### 2026-12-20 晚间增量（优先于下方 v1.6.10 快照）

- 本地分支 codex/upstream-jp-adaptation 通过 e75a986（父提交 0114f54、8c29393）真实合并上游 7 个提交。#273、#283、#286、#287、#288 对应插件与前次 PR head 无新增差异，保留本地原生实现、旧包清理范围及 5+1 外观基线。#290/#292 新增 KiboEggScanner，EggHud 共用前缀判断。733fac0 单独移植仍开放的 #291、#293、#295。随后按用户要求将 e63cdb8 快进推送到 origin/main，重新抓取后 upstream/main...origin/main 为 0 / 256。v1.6.11 指向 e63cdb8，[Windows 标签构建](https://github.com/CarolBcsi/Cabbird/actions/runs/50636900259) 已触发，未等待发布结果。常用包复查 60/60 握手与 1227 个文件一致。
- 合并后重新抓取主线和 139 个 PR，122 merged、12 closed 未合并、5 open，head 逐项相符。#126、#174 及 12 个关闭项沿用上次取舍，#162–165 均已合并，未重复移植。28 个可读来源仓库 174 个分支，DayDreamerDD/Cabbird-Sec 仍返回 404。独立框架实验与私人 CI 不引入。
- 当前 GameAssembly 和已整理 metadata 哈希与 game-dump-guide 记录相符，沿用配对 JP dump 和 35107086 表，client_version 仍为 unverified。KiboEggScanner/plugin.cpp 按 GetRemoteDynamicData 的 WorldMapObjCfgData 值类型读取。82 条蛋生成记录中 15 个特殊前缀，不能从前缀推断词条。扫描器 23 项和 EggHud 9 项离线检查通过。
- #291 dd4e19a 在 EquipHelper 0.3.0 加入绿装制作与防溢出，保留强化保护和熔炼逐项对账，修正余量扣算、取消/异常后自动失败状态、停止清理与过期扫描。核对 JP 19 类型 56 声明、products → accessory_customed → accessory 的 10 个配方及 147 件 2044 级记录，704 项离线检查及 75 组返还通过。#293 408daf6 在 ExplorationTools 1.2.0 增加双图轮替、独立目标和 200 米拾取上限。核对 QueryCityBirthPos、RequestTransfer、world_city 与 world_borthpos 的 100/101，保留副本领奖设置。native_aura.hpp 延迟击败复查限非指定目标，避免对巡回单目标错误归属。32 项筛选和配置检查、报告、拾取与副本领奖回归通过。#295 fd8a359 在 FpsUnlock 1.1.0 增加后台限帧，沿用 Unity targetFrameRate / vSyncCount，无外部表依赖，32 项离线检查通过。
- 733fac0 标准 RelWithDebInfo 构建、全量 i18n（有未使用键提示）、Profile、DamageStats 图标、Core 空 TLS 核对通过。干净安装和常用包均有 60 个内建插件（57 普通、3 开发者）通过入口握手，1227 个插件文件一致。原五个外观和五合一源码未改，包内互斥声明与五个 ID 相符。常用包原配置、状态、缓存及三个额外插件共 1077 个既有文件哈希未变。未进行游戏内验证、热重载或视觉验收，尤其换图全程、延迟击败计数、传送、生产交易和焦点切换仍待用户实测。

### 2026-12-20 上一轮核对（v1.6.10）

- 本轮常用包基线为源码提交 `9637ed3`，已通过标准构建并同步到 `.build/windows-vs2022/game-package/Cabbird`。共 59 个内建插件（56 普通、3 开发者），干净包及常用包均通过 59/59 入口、版本及作者握手和 1222 项插件文件比对。五原版和第六个 AppearanceSuite 在同一目录；原外观工具与宿舍外穿两份已有设置已导入五合一，原有 88 个配置及状态文件内容未改，AutoMill、Capture、PlayerCoords 三个额外插件保留原样，不计入 59。全量 i18n、Profile、伤害统计图标检查通过，另以关闭预编译头的配置重建了六个外观目标、KiboSkillAuto、EquipHelper、HomeAutomation、PerformanceTuning。实机测试由用户执行。
- 对应远端目标为 `origin/main` 和 `v1.6.10`；以实际远端分支、标签指向和 Windows 工作流的 tag push 运行记录核对。要求仅触发发布，不等候或推断 Release 成功。后续更新须保留此轮五个原版基线，功能修订只进 AppearanceSuite。
- 上游主线 `bcd637e` 已经由真实合并 `5094e98` 进入当前分支。复查 134 个 PR（115 已合并、7 Open、12 Closed 未合并），GitHub head 与本地引用无差异。25 个可读来源仓库 157 个分支，DayDreamerDD/Cabbird-Sec 返回 404，不能声称查到该仓库现有分支。用户 #162–165 均已合入上游，单列核对。非 main 的独立框架实验分支不当本体覆盖。
- Open 处理：#126 与 #174 在本地已有祖先，分别按 review 修复性能调节、家园多级生产；#273 同步材质与不透明度并保留本地持有状态隔离；#283 见下；#286 三个共用巡回入口在名单变化时刷新空点缓存；#287 对象检查器仅开发者可见，保留上游未提供调用监视的限制；#288 原生 C++ 零弦星鸣与补火，星决技手动，保留 #155/#226。外部 PR 的 GitHub 状态和本地移植不同，不代推他人分支。
- 未合并关闭项：#274/#260/#259/#220 已进本地历史，#247 与 #277 同项，#31/#25/#24/#13/#12/#2 保留本地对应的原生冷却、地图标记和稀有度扫描实现，#284 仅为历史 #174 构建的临时工作流，不引入第二条发布线。主线已合入的 #48 保留繁体目录；#237 家园静音与生产逻辑一并回归。
- #281 默认构建原生 C++。通过游戏既有数据接口读取当次登录的 `L_CatalogStore.getAllCatalog()`，核对两个图鉴映射、持有奇波 GUID、账号和实际批次，不携带 Lua 代码。增量只作预览，不允许按缺省零执行。特别注意：JP 3906 条任务定义中有 1085 条技能记录，但必须关联 `pet.iconographyTaskId`。500367 只引用 3115 开头的链，3133 是未引用定义，不能要求两条都同步。216/216 物种真实表关联通过，原生规划、日常委托、日渡尘影和单步操作有离线验证，不代表副本入口或施放已实机通过。
- 五合一 `carolbicsi.appearance-suite` 1.3.0 以原外观工具为首页，四个子页可返回；全套原生组件使用直接回调，不注册原版 IPC 端点。独立 AppearanceTools 1.1.3 和其余四个原版保留原 ID 和独立配置，原版间可共用 IPC。六个包同目录安装、分组启用。显示与账号实际持有分离，回滚按原代读取资源，不能混用新旧资产。合成回调 4374 项、原版回调 643 项均通过，含三语窗口、导航和启停清理；另有 36 个同 DLL 组合场景、双 DLL 共存、27 项迁移验证。宿主目录及启用管理 1066 项通过，20 次冲突拒绝未改写配置，54 次重新加载一致。均为离线结果，不是游戏画面验收。
- #126 保留本地先卸载再按需 GC 的顺序；新配置默认关闭追帧，既有用户设置不变。#174 纠正队列分摊、断点、库存复用、材料名称及纹理清理。#283 以 JP 配表 147 件、2044 条等级记录核对强化消耗与返还；存钱罐由用户预览和二次确认，逐件复核保护、保留量、回执、装备实例与全部四或五项返还，异常停止、不重发。669 项逻辑测试、75 组返还数据均通过，未在游戏内交易。

### 上轮交接记录（2026-12-19，进度已被上节取代）

- 排版复核：外观主面板记录文件与模型替换的五处输入/选择控件使用独立标题、稳定 ID 和整行宽度；主面板、宿舍、特殊宿舍和模型替换长错误信息优先换行。三语标题顺序、短 ABI 回退、合成目标重建、离线包校验和全量本地化检查通过；未做实机缩放或视觉验收，未替换常用包或删除独立插件。
- 原测试方案已废止：曾考虑隔离目录和四域配置，现统一采用上文同包六入口、五域非覆盖导入。原版和五合一不同时激活。逐页检查窄窗换行、长文本、缩放、分页和窗口位置；PartsHide 在 320/360/420/480/640 宽度用实际 Draw 回调检查按钮布局（94 个断言通过，非视觉验收）。
- #281 读取 JP tables/iconography_task.json 的 taskcondition（13081|物种|阶段目标）后，还须核对 pet 表引用。不能把两条定义相加，不能从单条 SCPetHandbookInfoSync.infos 增量推断全量，更不能用模拟测试解除门禁。
- 五合一交付门槛：逐一核对五个原插件的入口、配置、资源、UI、Hook、停止/卸载与功能行为；合并 DLL 可构建、单包有效、目录键齐全都只是结构证据。五个原配置域逐个保留并在新身份下读取，完整功能无法确认时不得写成“全功能完成”。游戏内验证由用户执行。
- 用户新增要求：把外观解锁与外观修改能力合并成最终一个插件，保留原有全部外观、透明度、材质、配置和本地功能；先核实原插件的功能和包身份、设置迁移与生命周期，再实施合并，不能只改界面或删除旧插件。解锁产生的本地合成状态不能伪装成账号真实拥有记录，停用和卸载时必须正确清理；合并草稿的验证范围与未完成项见下文
- 本轮交付三项：真实合并最新 upstream/main、#281 KiboSkillAuto 全功能原生 C++ 移植、外观插件共用 Hook 与生命周期/清理问题处理；随后完成构建、常用包同步、提交推送和 Release 触发
- 用户自行进游戏验证全部功能并反馈；继续执行源码、构建和相关离线验证，但待用户实机验证不阻断本次交付，不宣称游戏功能已实测通过
- 停止周期性重新加载调查；用户认为可能是网络原因，此归因未被诊断证实
- 历史缺项不自动恢复为本轮任务：GachaTracker 共享回执、BackgroundMute 最终恢复、AutoMill 迁移及 Capture 对等性等另行保留记录；本轮三项直接依赖的问题仍须处理
- 指导文件随实际实现、构建、部署和远端状态更新，不把计划写成完成

### 三项收尾历史快照（2026-12-19，非当前状态）

- 旧草稿曾用 AppearanceTools 身份合并组件、移除独立 target、关闭 KiboSkillAuto，采用四域迁移，52/53 仅为当时的安装/声明数。已改为 AppearanceSuite 新身份、原五项全部保留、默认构建 KiboSkillAuto 和五域迁移。不要沿用草稿的包数、目录冲突规则或旧工具。
- #281 原先只有增量观察。旧数据源不能视为全量；当前来源、实际表引用与操作边界见上方本轮核对。
- 补充离线显示偏好导入工具，见 tooling.md。通过新旧透明度数组、版本和取值错误、目标已存在、重命名失败清理等临时目录验证；常用目录预检返回 No legacy settings，未改用户文件。此工具不代表宿主已实现自动迁移或解决旧包共存问题

- 已推送 5094e98 至 origin/main，父提交 165b024 / bcd637e；推后重新抓取两端并确认 upstream/main 为 origin/main 祖先，上游独有 0、本地独有 245（该合并点）。保留 #267 本地增强；#281 只提交默认关闭的原生实验目标，未引入 Lua，不代表功能对等。外观及装备助手草稿未提交。刷新后本地有 134 个 PR 引用，非功能验收数量。未部署、未发版

- 已用 2b69e70 保存此前插件修复；真实主线合并为 cd1009a，父提交为 2b69e70 / 39c039f，upstream/main 祖先检查成功，计数为 0 / 243；这是首次合并时的本地历史结果
- 合并保留本地完整 DamageStats 及原生 EasyRotation，不恢复 Lua 包；删除自动合并造成的重复 CMake 登记和 UI 接口代码，保留 UI 恢复通知及严格图标包检查
- 吸收家园手动领取的 8/8/1 分批续接和已发送前缀保护、探索采集分类过滤及关窗状态清理；本机生产路径离线回归通过，雷达目标重建通过
- 此前 PR 清单为 131 项（114 merged / 5 open / 12 closed）；#283 为装备助手新功能，尚未完成逐项适配；#284 已关闭，为历史 PR 单独构建工作流，不纳入统一构建。#281 仍在原生实现中，外观合并与真实拥有记录隔离仍在处理，不能据此报告整项完成；最终交付前必须重新核对 PR heads 与主线
- 游戏实测由用户执行；本轮不再调查周期性重加载，也不把网络原因写成已证实结论
- DormOutfit 与 ModelSwap 共用私有模型 Hook 协调器，显式模型替换优先，原始模型读取使用线程旁路；同层 generation 重叠拒绝接入，持有者卸载后由存活插件在下一更新接管，期间可能短暂显示原始模型（当前更新间隔约 2 秒）
- 两个独立编译 DLL 的生产路径离线夹具已验证双加载顺序、唯一 Hook、优先级、原始读取、并发发布/卸载、接管和创建/释放/refresh 故障；这是独立测试进程的结果，不是游戏内效果验收
- 外观合并初步代码核对：AppearanceTools 包含衣柜、角色/奇波皮肤与宿舍外观本地解锁；SpecialDormOutfit 包含特殊外观、网格/材质及透明度，并按真实拥有记录控制部分效果。合并前两者是独立 DLL、插件 ID、配置与资源目录；需完整迁移设置、包资源和清理顺序，且不能简单放开拥有判断或删除旧插件。此前异步所有权 IPC 为双插件过渡方案，最终单插件设计需重新评估，不能称合并完成
- 两个插件配置由宿主按各自 owner 的 configuration_directory 隔离；合并后不能假定新身份可以直接读取旧身份配置。还须处理常用包中旧插件残留导致重复加载，保留用户配置和数据，不擅自删除
- 合并迁移准备：工作区新增 ReliableStorage 的 WriteAtomicIfAbsent，沿用路径安全检查并在最终重命名时拒绝覆盖；既有目标、竞争、越界与 junction 离线检查通过。历史二合一版为 cabbird.appearance-tools / 1.2.0+combined；版本标志尚未用于互斥或迁移。跨 owner 迁移尚未接入；白名单、schema 校验、初次加载/启用/热重载期间旧插件并发阻止和故障恢复仍待实现，不得以底层测试宣称迁移完成
- 外观合并进行中：现有工作区已将两个组件组合到 AppearanceTools 单 DLL 并共用 Localizer，真实宿舍拥有查询通过 Game 域直接协作，未知结果不回退至合成 getter。合并 target 构建、组合生命周期 mock、拥有状态提供者及消费者离线夹具通过；消费者夹具曾因把 System.Array 错误模拟为值类型失败，修正夹具后复跑 13/13 通过，direct 19/19 通过，这不是游戏内验证。跨 owner 旧配置迁移、旧包重复加载处理及真实宿主启动失败测试尚未解决，不能部署或视为合并完成
- #281 原生入口和执行引擎仍为草稿；已补中文目录、模型和部分模拟状态机测试，但原 Lua 读取 L_CatalogStore.data.petCatalog，现有原生路径只观察加载后的增量同步，未证明完整图鉴来源。当前 Snapshot 故意 fail-closed，扫描、自动开始和游戏操作单步不可用，离线门禁测试及目标构建通过；必须找到可验证的完整原生数据源并完成全流程对照后才能解除保护，不得将该草稿当作完成版发布
- #283 EquipHelper 原生差异已在工作区应用并构建；新增配表与本地 JP 表核对一致，本地 Stop 保存失败保护保留。发现原存钱罐流程将任意余额变化或超时当到账，当前暂时在发请求前禁用存钱罐，不能声称完整移植；15 项规划规则及禁用入口离线检查通过，强化 Fatal 锁、回执/取消/到账时序仍待核验，尚未部署或提交
- 当前草稿已通过标准全量构建、56 个插件离线包校验与 56 个 DLL descriptor 握手、全量 i18n/Profile 检查；包校验过程中修正了 EquipHelper manifest 描述超长。构建和握手不代表功能验证，#281/外观迁移/#283 的上述阻塞仍在；常用包未安装、Release 未触发，草稿提交情况以本节开头为准

### 每轮适用的整合步骤

1. 先记录 `git status --short --branch`，保留无关的已修改、未跟踪文件和本地用户数据。
2. 获取上游主体仓库最新代码，检查新旧 PR（Open、Closed，含后续更新）；已合并 PR 先确认是否随主线进入，未合并 PR 逐项看差异、讨论、构建及适用性。**抓取 PR 不等于整合**。
   - 对上游 `main` 必须做真实、可审计的 Git 历史整合：把最新 `upstream/main` merge 到目标分支；功能已在本地移植也不等于上游提交已进入历史，cherry-pick 不替代本任务的主线祖先关系验收。结束必须检查 `git merge-base --is-ancestor upstream/main <目标分支>` 和 `git rev-list --left-right --count upstream/main...<目标分支>`，并在远端复核，前者成功且后者第一列为 0 才能称主线整合完成。不得用 `merge -s ours`、改写祖先或仅推送到 `origin` 掩盖 behind；用户分支仍落后时，继续解决内容及历史整合，不为该整合任务发 Release。
3. 跳过用户自己的上游 PR #162、#163、#164、#165，不能把它们当作外部上游输入；本地已有相应功能仍须保留。
   - PR 清单要逐项核对 Open、Closed 和已合并状态；用户自己的 PR 单独跟踪，不当作上游输入，但仍确认 PR 维护状态、冲突、checks 与远端 head。上游所有 PR 的处理结论要明确区分“已随主线合并”“已 cherry-pick/移植”“不适用/冲突待处理”，不能只因 PR refs 已 fetch 就称全量 PR 已整合。
4. 上游有的新功能与优化尽量吸收；上游删除或没有的本地独有功能、插件、数据调用路径仍须保留。不能直接用上游覆盖本地，也不能因旧 PR 与新代码冲突而回退现有实现。对重复功能比较行为后只移植缺失部分。
5. 新移植的功能优先原生 C++，不要把 Lua 版直接带进本地。尊重 SDK、Profile、i18n、配置持久化、线程和生命周期边界。
6. 对上游以 Lua 实现、而本地已有原生 C++ 插件的 PR（本轮明确包括 #226 EasyRotation），逐项比较最新 PR head 与本地实现；只补本地缺少的行为，并用本地原生 C++、宿主 SDK、Profile/i18n/配置规范实现。不得把 Lua 文件/运行时作为捷径，也不得因本地已有同名功能就跳过差异审查。保留本地更完整行为与兼容性。
7. 对尚未处理完的指定 PR（本轮明确包括 #237 HomeAutomation 与 #273 SpecialDormOutfit），先刷新 PR head，再按功能点核对当前源码；选择性移植有效修复，保留本地独有功能、资源、标识和生产能力。整支 PR 会覆盖/删除本地实现时禁止直接整支合并。每项完成后更新对应验证、常用测试包和本指导中的实际状态；构建或静态验证不能写成游戏内已验证。
8. 每次完成一轮上游整合后，必须重新 fetch 上游主体与用户仓库目标分支，并再次完整核对上游主体及 Open、Closed（含未合并）PR 清单和最新 head；按本地代码逐项确认哪些已合并、哪些已移植、哪些无需处理及理由、哪些仍待处理。用 Git 祖先关系与提交计数确认最新 upstream/main 已进入目标历史；未完成这次复查前，不得报告“所有代码/PR 已拉取并整合完成”，也不得触发该轮 Release。
9. 用户要求的是完整功能，不得只移植 PR 的一部分就结束。对 Lua、脚本或上游描述中出现而本地原生插件缺少的每项能力，必须逐项从当前日服 dump、已解密 metadata、资源表和解包档案核对真实类型、字段、方法形状、技能时间轴与资源标识，再用原生 C++、SDK、Profile、i18n、配置持久化和正确线程域实现。若证据不足必须继续查档案或明确记录阻塞点，不能以“已有相似功能”代替缺失功能。
10. 每次 PR 整合结束前必须建立功能对照：上游本体 + 所有适用 PR 的功能项、本地原生实现位置、当前 dump/解包证据、构建/离线验证和游戏内验证状态。任何“未实现”“仅部分实现”都必须留在清单中并继续处理，不能触发完成交付或 Release。
11. 因游戏更新而改动的接口、元数据、表、方法形状及客户端差异要用当前证据核对，特别是日服；不要猜偏移、图标、材料或测试结论。必要时使用现有 dump、解密和资源解包工具，工具留在对应目录方便以后使用。
12. 调查游戏周期性重新加载时，区分正常传送/切图与插件引起的异常；以日志和可复现证据定位，不能凭猜测归因。
13. 做性能、加载或内存优化时，先确定可观察到的成本和所属边界，再做最小改动。必须保持现有插件能力、用户设置、游戏资源读取路径、兼容降级行为和热重载/卸载生命周期；不得以减少功能、跳过校验、改变默认行为或引入未经验证的缓存来换取指标。优化前后用相同输入或可重复场景比较相关成本，并覆盖受影响的功能路径；没有可比基线时明确标注，不能声称已证明性能提升。
14. 用户可见行为或插件启停、依赖、配置、资源和兼容数据有变化时，逐项核对受影响插件的功能，不以“项目编译通过”代替功能验证。优先使用已有独立验证与离线输入；需要游戏对象、方法或客户端行为才能确认的，使用当前客户端（尤其日服）的 dump/Profile/日志证据，或明确标记“未做游戏内验证”。不得为满足清单而臆测每个插件正常或失效。

## 2. 性能优化与游戏更新后的插件验证

### 合并后的强制核验顺序与本次全量范围

- 本次用户明确要求核对全部插件及其全部功能，并追查最近几轮的主线合并、PR 移植、原生转换和冲突取舍；不能只查最新 PR 或 EasyRotation。清单从受版本管理的构建登记、manifest、源码及常用包交叉取得，未登记或仅常用包存在的插件也要列出来源缺口，不能悄悄排除。
- 逐功能按“上游与本地行为对照 → 当前 JP dump 类型/字段/方法合同及相关解包表/资源匹配 → 原生日服适配 → 保持功能的优化 → 最终源码二次复验”推进。以后每轮覆盖当次合并及其共享依赖影响范围，不把这次全量要求默认扩展到每次任务。
- 每项写清源码位置、上游提交或 PR、dump 声明与资源证据路径、支持客户端、缺失能力、已执行验证及待实机项。方法名相同不证明参数、返回值、接收者、时序或资源语义匹配；资源无关项需有源码依据。
- 优化前先确认适配正确，优化后用相同输入复查原功能、配置、资源读取、线程和生命周期；没有可比测量不能声称性能提升。构建、离线合同、包同步和日服实机结果分别记录，失败、部分实现、未检查都不得冒充通过。
- 全量核验同时检查插件组合：共享 Hook 的独占所有者、同一游戏回执槽、设置最终保存、卸载恢复及合成数据对其他插件的影响。逐插件独立通过不能代替组合检查；发现冲突时记录具体双方、宿主合同与受影响功能，未修复不得写为全功能完成。
- 全量核验尚未完成时不得以先前构建/发布记录宣称全插件可用，也不得据此触发本轮 Release。规则写完不等于核验做完。

### 性能、加载与内存

1. 先从源码、调用关系、日志或可重复测量定位实际开销；区分启动/插件发现、加载与卸载、热重载、每帧工作和常驻内存，避免仅凭代码外观推断瓶颈。
2. 优先减少已证实的重复 I/O、重复解析、无效分配和不必要的资源生命周期重叠；不得改变操作顺序、可见结果、错误处理、线程域、插件依赖或卸载完整性，除非需求明确要求且兼容行为有单独验证。
3. 修改前后记录相同场景、相同构建配置下的测量方法与结果。若无法稳定测量，说明优化的机制与预期影响，并将性能收益标为未量化；功能正确性仍需独立验证。
4. 检查峰值与稳态内存、临时文件缓冲和映射资源的释放时点；不得因提前释放而留下悬空引用，也不得把构建产物、缓存或游戏进程改动当作源码优化。

### 游戏更新后的插件逐项核验

1. 更新前后比较当前客户端版本、dump/Profile 与插件使用的游戏接口、字段、资源标识和方法形状；优先走已验证的 `cabbird.profile` / metadata 路径，不能凭版本号或旧偏移认定兼容。
2. 从当前构建配置和插件 Catalog/manifest 列出实际插件，逐项记录：插件及主要功能、游戏更新触及的依赖、Profile/元数据证据、对应验证方式及结果。无游戏专用依赖的插件也要确认这一判断有源码依据。
3. 分层验证并如实报告：源码/静态检查、对应插件构建、离线或合同验证、热重载验证、当前客户端实机验证。只报告实际完成的层级；需要游戏运行才能确认的功能标记为待实机验证。
4. 对失败或证据不足的功能，记录具体失效点和受影响能力；按架构要求降级为 `UNAVAILABLE` 或保持安全不可用状态，不猜测新偏移、不静默移除本地独有功能，也不把插件整体可加载等同于功能正常。
5. 修复后重新验证原有功能和更新适配路径，并确认配置、数据调用、资源打包、插件依赖及卸载/重载行为未回归；只部署受影响且已验证的构建产物。

## 3. 验证、交付与发布

1. 按 `AGENTS.md` 和 `.agents/tooling.md` 构建受影响 target、做对应的 i18n/Profile/包/合同验证及 `git diff --check`；构建、离线验证、热重载、玩家实机验证分开表述。
2. 任何插件或核心的源码更新，验证后把相应**构建产物**同步到常用测试包 `D:/AzurPro/Cabbird/.build/windows-vs2022/game-package/Cabbird/`，插件位于其 `plugins/<插件名>/`；同步 manifest、locales、profile、assets 等受影响包内容，保留该目录的用户数据，不拿构建包代替源码提交，也不改正在运行的游戏文件。
3. 用户明确要求提交/发布的任务：仅暂存明确的源码和文档文件，不提交 `.local/`、`.temp/`、`.build/`、dump、日志或无关文件；使用 Conventional Commit。推送到用户仓库的目标分支，不擅自另建发布分支；推送前核对远端头，禁止强推。
   - 对“把本地整合提交到仓库”的要求，先把当前工作区源码与必要指导文档完整分组审查；显式排除 `.obj`、本地 `.dll`、`graft/` 等生成索引、构建物和临时数据。分支指向用户仓库默认分支且与远端头一致时，按用户要求提交并普通推送到该远端分支；若分支或远端状态不一致，先保留工作区并查清提交目标，不用强推。
   - 提交后从该提交的源码重建受影响插件；对本轮更新过的所有内建插件，优先使用标准 `windows-relwithdebinfo` 配置完成整套构建。把对应构建树产物及包资源同步到 `D:/AzurPro/Cabbird/.build/windows-vs2022/game-package/Cabbird/plugins/<插件名>/`，核对文件清单与哈希并保留用户数据。无法完整构建或某插件失败时，明确列出插件和原因，不以旧 DLL 冒充新构建。
   - 主工作树与 PR 专用工作树分别记录分支、提交、目标远端和验证；PR 冲突修复应留在原 PR 分支，除非已按整合原则将其功能另行纳入主工作树。检查 GitHub PR 的新 head 与 checks；branch push 触发的 build 不等于 Release，Release 仍按下条 tag 规则。
4. 远程 Release 由 `.github/workflows/windows.yml` 的 `v*` tag push 触发。必须使用未占用的新版本 tag；用户此轮只要求触发后即可，不必等待发布结果，但必须核实 push/tag 成功，不能把普通 branch build 误称 Release。
   - 上游整合任务在创建 tag 前重新 fetch 上游和用户目标分支，确认两项主线祖先/计数检查通过、已验证的整合提交确实在目标远端且没有待合并冲突；若上游又前进，先合并与验证新提交。工作流触发后只需报告触发状态，不以“发布已成功”替代未等待的结果。
5. 对 PR 或功能未完成、未验证、未部署之处逐项标明；不要为了凑“全部完成”合入有缺陷或过时的 PR。

## 4. 数据、资源与辅助工具

1. 游戏目录由 `D:/YostarGames` 查找。当前日服 IL2CPP dump 和工具统一放在原有目录 `D:/AzurPro/Cabbird/.temp/ap-metadata-output/`：最新一组输出为 `current-jp-35107086-2026-12-17/`（`dump.cs`、`il2cpp.h`、`script.json`、`stringliteral.json`、`DummyDll/` 和 `global-metadata.decrypted.dat`）；Il2CppDumper 与其 `config.json` 位于 `tools/Il2CppDumper/`，metadata 解密器源码与说明位于 `tools/AP-MetadataDecryptor/`。操作步骤与校验命令见 `.agents/game-dump-guide.md`。旧快照文件仍在该目录根部；不要覆盖或误认成当前输出。
2. 当前日服资源表位于 `D:/AzurPro/AzurPromiliaData/JP/tables/`，版本与数量记录在 `D:/AzurPro/AzurPromiliaData/JP/version.json`；截至 2026-12-17 记录 2,265 张表、`raw_base_package` / `raw_streaming_package` 为 `35107086`，其中 `client_version` 明确为 `unverified`。不要据此推断客户端二进制版本，也不要把资源号 `35107087` 的本地化/覆盖报告当作 IL2CPP dump 版本。解包资源根目录为 `D:/AzurPro/AzurPromiliaData/`。这些路径是当前发现的证据位置，后续任务须重新核对文件与版本。
3. 需要重 dump、解密或解包时先按 `.agents/game-dump-guide.md` 操作，并比对旧表和新表，说明新旧表实际路径与差异，不能把旧数据称为新数据。解密器和 Il2CppDumper 的工具位置见上；另有对应资源解包工具时应使用并保留在其对应目录；不要假定工具或密钥仍有效。
4. 大体积原始快照、中间产物和硬链接是否保留取决于当前任务和用户决定；此前用户希望只保留可复现工具、必要的新表和简明操作引导，并避免无谓占用 C 盘或近 200 GB 空间。删除前必须核对实际路径、依赖和是否可重建，不把历史对话当作删除授权。
5. 辅助工具若直接读取游戏原有资源，不能随意改成依赖另存的大型解包副本。报告、头像、素材必须用可确认的游戏原图和实际数据，不用猜测或占位资源冒充原生结果。

## 5. 当前可核对的进度（非全局完成声明）

- 当前本地分支为 `codex/upstream-jp-adaptation`，用户仓库发布目标为 `origin/main`；执行前重新核对远端与分支。
- 曾将上游主线与多个 PR 的有效改动本地整合，包括 #222 的 ModelSwap/Combo、#226 的 EasyRotation 原生防御；这些仍需以当前文件和验证为准。
- 本轮针对 #237 已在本地适配 HomeAutomation 自动收获语音静音：独立设置、两类语音/音效 Hook、保留奖励弹窗设置及原有家园逻辑。HomeAutomation 目标构建、i18n、Profile、包校验通过，插件包已同步到常用测试目录并校验四个变动包文件的哈希；尚无本机游戏内验证。提交、远端及 Release 是否完成，以 Git 和远端结果为准，不预先标为完成。
- 其他 Open/Closed PR 的逐项取舍、游戏内验证和周期性重加载问题，不因本轮 #237 的完成而自动结案。

- 2026-12-18 本轮已 fetch 上游主线至 ac059e4，并获取全部 PR head 引用；审查 Open/Closed PR 时跳过 #162–#165 作为外部输入。#213 的星结过滤、多物种借位、最近坐标引导及禁止借位传送路径已由本地覆盖。#222 的模型名称/编队恢复、#245 的收获波次/牧场错峰/经验提示静默、#247 的数字阈值输入、#252 装备助手、#255 及 ac059e4 的动态服装目录/拥有检测/游戏原名标题已整合到工作区；不是已创建合并提交或推送的声明。
- 本轮保持本地 DormOutfit、AppearanceTools 等能力及打包，不照搬上游退役这两个插件的删除名单。保留原生 EasyRotation、本地 UI 追加接口、JP 资料、家园生产与收获语音设置。#226 精确审查发现原生防御在弹体开关、无 alert 区域、待执行闪避、慢速弹道、魔女时间持续状态和追踪生命周期上存在差异，现已补齐原生实现：弹体开关仅控制闪避、区域独立扫描、保留待执行闪避、慢速弹道 ETA、完整魔女时间及退出后 15 tick、真实伤害窗口和实体生命周期清理；未以“已有插件”代替功能比对。
- 本轮已构建 EquipHelper、ModelSwap、RouteCapture、WorkKibo、BossKibo、HomeAutomation、SpecialDormOutfit，完成对应 i18n/Profile/包校验和常用包同步；22 项波次/装备保护合同及既有 17 项调度合同通过。新增请求及经验提示方法在当前 JP dump 中有声明证据，尚未进行游戏内验证。没有创建 commit、push 或 Release，已有未提交与未跟踪文件保留。
- 随后发现并接入新 PR #256（head b78eef6，功能基线 c66428a）：KiboRelease 1.1.0 增加串行批量锁定/解锁、回执间隔、锁定筛选、独立价值评价与剧情唯一/牵绊保护，保留原有 reserve 优化。当前清单为 116 个 PR（101 merged、8 open、7 closed-unmerged），这是核对清单数量，不代表每个 PR 都应无条件合入。KiboRelease、HomeInventory、EquipHelper 及共享头相关六目标构建通过；27 项放生保护合同、147 key 本地化及 Profile 检查通过，三个包已同步并通过离线包校验；新增资源、清单和 DLL 与常用包逐文件一致。

- EasyRotation 最终构建通过，37 项新增防御合同、既有闪避/弹道测试和 56 项追击检查通过；i18n、Profile、离线包校验通过，已同步常用包并核对 DLL/manifest/locales 一致。游戏内验证和性能收益测量仍未执行。本轮为工作区内容整合，没有创建 Git merge commit、推送或触发 Release，分支仍显示 behind 8，不能称 Git 历史已合并完成。

- 2026-12-18 后续交付：主工作区已完成 RelWithDebInfo 全量构建（全部内建 target 成功），全插件 i18n、Profile 检查及 `git diff --check` 通过；`cmake --install ... --component GameRuntime` 同步常用测试包。对 build package 与常用目录逐插件比较运行文件及包资源 SHA-256：57 个插件目录、0 差异（忽略 `.pdb/.lib/.exp` 调试/链接文件；常用目录原有 `.cache` 用户状态保留）。提交 `28d959e` 已 fast-forward 推送至 `origin/main`，推送前确认远端旧头等于提交父节点；GitHub Windows workflow run `50329525687` 已触发，最近查询为 `in_progress`，不能据此声称远程构建成功。未创建 tag，故未触发 GitHub Release。未完成游戏内实测。
- 同日上游 PR 专项：#164/#165 冲突修复分别留在原 PR 分支，提交为 `61cecad4e7752e77d76926498cb819720e83d7f4` 与 `05a88146bc8d1fd503e6ddcb81bfa0d0ae26e949`；#164 当前上游 build 曾显示成功，#165 build 检查仍在运行。它们仍需按 GitHub 当前状态复核，不能与 `origin/main` 本次提交混作同一分支修复，也不能因此宣称所有上游更新/PR 已整合。
- 后续发布已推进：指导规则提交 `c9127fb` 已推送 `origin/main`，未占用版本 `v1.6.7` annotated tag 已创建并推送，远端 peeled target 为 `c9127fb7046311769d4edc1db9b1d3bbc36eacd3`。对应 Windows run `50330138565` 已触发，最近查询 `in_progress`；按用户要求只确认触发，不等待发布。发布源码与上面通过本地构建的 `28d959e` 相同，后续提交仅修改指导文档。本地工作树与上游的历史仍显示 behind 8，尚无完成上游 Git 历史合并的证据，不能将本次 main/tag 推送表述为所有上游 PR 已合并。

## 6. 每次任务开始及结束检查

- 本轮补做 `upstream/main`（`ac059e4`）的真实 merge，解决 25 个冲突文件；保留本地独有插件、家园生产扩展及 NativeArt，接入上游 HUD 数据公共头。UI ABI 保持上游 `combo` 位于 464，本地扩展追加于 472/480/488，表大小 496；因此宿主与插件必须同时更新，不能混用旧布局的二进制。
- 合并源码的全量 RelWithDebInfo 构建、UI 全字段静态布局检查、已安装 SDK 四个外部示例构建、全插件 i18n/Profile、Core 空 TLS 检查和相关离线合同已通过。常用包已安装同步，57 个插件的 1,188 个运行文件/资源哈希一致，保留用户数据；未进行游戏内验证。提交、推送和最终祖先关系须以本轮后续 Git 实际结果为准。
- 2026-12-19 本轮真实 merge 提交为 `92af7c7`（父提交 `083fa37`、`ac059e4`），已普通推送至 `origin/main`。推送后重新 fetch 双方主线，祖先检查退出码为 0，`upstream/main...origin/main` 为 `0 / 206`，确认当次远端主线已不落后；后续须重新检查，不能永久沿用这个结果。此前 `v1.6.7` 不包含该合并，不将旧 tag 当作本次整合版本。
- 本轮再次查询 GitHub 全部 PR 并抓取 head：116 项（101 merged、8 open、7 closed-unmerged），相较上一轮 head 变化 0、远端 PR SHA 与本地 refs 不一致 0。这个清单核对不等于游戏内验证。#126 的 `5b95ee7`、#174 的 `3bae00b`、#220 的 `dd82b77` 均已是当前祖先，且对应性能调节、分层生产、无伤害跳过逻辑仍在；#220 的击杀判定保留后续 #223（`559aa1b`）更严格的死亡确认，不恢复旧版“掉血后消失就算击杀”。本地 #126 保留自动强制 GC 独立开关，#174 保留图标、JP 队列确认和新版调度。
- 其余 closed-unmerged PR 按“移植/后续实现覆盖”记录，不能声称原 head 已直接 merge：#2/#31 由 #79（`eaebd33`）及当前 NoSkillCD 的 typed EntityManager 路径覆盖；#12 经 `32a3592` 引入并由 #46（`0662355`）演进；#13/#25 由 #78（`9d79cb0`）及当前 MapMarkers 扫描、筛选、导航与顺序拾取覆盖；#24 由 `2659455` 移植，保留 JP 捕捉重试、重新定位及句柄清理。这些是源码与历史核对结果，不是游戏内验收。
- 本次整合发布 tag 为 `v1.6.8`，远端 peeled target 为 `4ee042ba13bb30859e60814f8d255cdbe902e8a5`，包含合并 `92af7c7`。创建 tag 前重新 fetch 后主线计数为 `0 / 207`；GitHub Windows run `50335704699` 已由该 tag 的 push 触发，查询时为 `in_progress`，按用户要求不等待发布结果。后续若主线只有指导文档提交，不移动已发布 tag；源码修复需新 tag。
- 2026-12-19 后续上游检查：GitHub API 的 `CabbirdAP/Cabbird` `main` 仍指向 `ac059e4`，本地 `upstream/main` 相同；本地分支已包含它，计数为 `0 / 221`。Git 对 `origin/main` 与 `upstream/main` 的 fetch 均遇到连接重置/超时，因此本轮没有刷新用户仓库远端，也没有推送。
- 本次再次分页核对 GitHub 全部 PR：123 项，101 merged、15 open、7 closed-unmerged。Open PR 中的 #259、#260、#261、#262、#267 已分别以真实 merge commit 并入本地分支（`205cf44`、`35ceda6`、`129755c`、`a232375`、`8e57e3e`）。#262 与本地探索目标扫描及报表按需构建重叠，合并时保留本地扫描和报表实现，只补木材/矿物分类与独立选项。#267 保留本地 `PerformanceTuning`，新增独立 `PartsHide` target；精确掩码解析会去除行尾空白，因此整理掩码行空格不改变分组区间。
- 同轮审查发现 #256 的 KiboRelease 批量锁定/解锁、#247 相关的 `input_uint32` 目标输入、#237 的 HomeAutomation 收获语音静音已存在于当前源码；不重复覆盖。#226 的新增 EasyRotation 行为随 Lua 资源交付，不符合本仓库原生 C++ 移植要求，不能把其 Lua 代码直接合入。#271（GachaTracker）和 #273（SpecialDormOutfit 更新）是新的大范围 PR；Git fetch 不可用，当前没有这些 PR head 的本地 Git 对象，故本轮未将它们伪称为已整合。#273 还涉及安装包目录改名和较大范围的外观实现迁移，需取得可审查的提交后再处理。
- 本次完整 `windows-relwithdebinfo` 构建成功，PartsHide 与 ExplorationTools 的 i18n/Profile 校验和四个受影响插件的离线包校验通过；`MapMarkers`、`StoryTools`、`ExplorationTools`、`PartsHide` 均已同步到常用测试包，构建目录与常用目录的插件包文件哈希一致。没有进行游戏内验证；编译和离线包校验不能证明游戏中的弹窗、任务、采集或新插件行为正常。

- 开始：读 `AGENTS.md`、本文件、相关 `.agents/` 文档；查 `git status`、远端、当前代码与适用的游戏/dump 证据。
- 结束：列出真正修改的源码、构建/校验/游戏实测分别做了什么、构建包与常用目录是否一致、提交与远端/tag 的准确结果，以及尚未完成的项目。

- 2026-12-19 后续刷新：Git fetch 已恢复；upstream/main 仍为 ac059e4a7edc9e7d0620205737ed6b4f27600769，origin/main 为 c34a6c61dd3ac2066aa26aea396810f4075e157d。当前工作分支含两者，分别领先 upstream 226、origin 18 个提交；本轮没有推送或发 Release。
- 刷新 GitHub 全部 16 个 Open PR head，发现新增 #274，并更新 #226、#237、#273 等引用。#271 以真实 merge commit c2dd5b7 并入，新增原生 C++ GachaTracker；目标构建、40/40 i18n、Profile 与离线包校验通过，已同步常用测试包。
- #274 以真实 merge commit 2e63ada 并入。RouteCapture 每轮完成后会在当前地图回待机点等刷新；等待挖矿启用时保持挖矿流程。RouteCapture、WorkKibo、BossKibo 构建及 Profile 检查通过，三包 i18n 检查通过（WorkKibo 有既存 unused key 提示）；四个受影响插件包校验通过，构建包与常用测试包的运行文件哈希一致。没有进行游戏内验证。
- #237 最新 head 含 7 个后续收获语音/批次修复，但完整 PR 树会改动或删除本地 HomeAutomation 的资源与多步生产实现；本轮未整支合并，需把可移植修复逐项对照当前实现后再处理。
- #273 最新 head 90241fa 含大范围 SpecialDormOutfit 行为改动及发布目录重命名。当前构建流程没有调用其旧包清理脚本，直接改目录会在常用包留下旧路径；本轮未合并，维持现有包目录，等待逐项核对本地外观功能后移植。#226 最新 head 85f5453 的实现依赖 Lua 资源，本轮未合并，不将其报告为已整合。
- 2026-12-19 历史记录纠正：#237（5aac90f）、#273（c16acee）、#226（e6500d9）有真实合并提交，但不能据此称功能完整。全量核对发现 c16acee 丢失 7 个本地插件构建登记、HomeInventory 的 pet_dna.json 和 SpecialDormOutfit 的 NOTICE 打包声明，并引入删除仍支持本地插件目录的清理规则；本轮已恢复这些构建/资源声明，并把清理名单收窄为改名后的旧 SpecialDormOutfit/SpecialOutfit 目录。e6500d9 实际实现为 cancelFaranta / 111001，不是源千代 104001，且缺少上游取消时机、后闪/闪A状态与快速蓄力等能力；此前“源千代已完成”的描述错误，尚待完整原生修复。#237 的语音窗口与 #273 的行为适配仍须继续逐功能验证，不能将构建通过当作保留全功能的证明。

- 2026-12-19 日服 dump 功能核对：当前配对输出为 `.temp/ap-metadata-output/current-jp-35107086-2026-12-17/dump.cs`。快速蓄力必须以该 dump 的真实声明为准：`SkillPlayer.Update(float)`、`SkillPlayer.get_subSkillPlayer()`、`ISubSkillPlayer.GetCurrentFrame()`、`ConfigSkillControlData.skillPlayers`、`ConfigSkillPlayerData.skillTrackDatas`、`ConfigEventBridgeBehaviorData.startFrame/frameCount/skillId/skillIndex`、`ConfigChargingBehaviorData` 以及 `TDHeroTable.GetAllHeroList()`。不得用 Lua 文件或猜测偏移代替这些入口。
- 2026-12-19 全功能原生实现要求：上游 PR 的 Lua/脚本逻辑必须逐项转换为 C++，包括英雄表扫描、Charging bridge 阶段识别、无伤害/多阶段/不同后续技能形状筛选、Loop 阶段停点和逐帧 `SkillPlayer.Update(1/60)` 推进；直接调用最后技能不算实现。配置、缓存、失败降级和 UI 必须保留，未完成或只实现当前英雄的版本不得标为完成，也不得触发 Release。
- 2026-12-19 dump/解包证据要求：每次发现缺少字段、技能阶段或资源信息，先在当前 JP dump、`D:/AzurPro/AzurPromiliaData/JP/tables/` 与 `D:/AzurPro/AzurPromiliaData/apc/combat_skills.json` 交叉核对，再修改 Profile 或插件；必须记录证据路径、字段/方法名、实际实现位置和验证层级。构建通过、离线包通过与游戏内功能通过必须分开报告。

## 7. 本次全插件核验状态（持续更新，不是实机验收）

本轮已核对 57 份受版本管理的 manifest，恢复后登记 56 个内建 target；PlayerCoords 有明确归档记录。全量标准 RelWithDebInfo 构建成功，随后 WorldTools 修改已单独重建成功。全插件 i18n/Profile 静态检查通过。以下构建与静态状态不能替代逐功能行为验收；没有游戏内测试，不宣称全量任务完成。

- 输入复核：本机 GameAssembly SHA-256 为 B5AF96A0DF164E246C9C5C89DD8B83CE7359F32D2A390E61681629A0F0EB244F，与现存 JP Profile 记录一致。未重新解密或解包；使用既有可读 dump 和 JP 表，资源 client_version 仍为 unverified。
- 99 个 JP 插件 Profile 的已知 RVA 入口候选按 SDK 合同核对全部匹配，含 6 个必须先解码 E8 callOffset 的候选；初次直接比较源 RVA 的不一致已排除，未修改正确 Profile。未覆盖无 RVA 的扫描候选、布局或时序语义。
- Core 产物 TLS 目录为 0/0、无 .tls 节；UI 全字段 ABI 静态断言编译通过。历史合并前 target 集合与修复后集合比较，无遗失项；清理规则在 .temp 独立目录验证支持包及其用户状态保留。
- 可字面提取的 304 个 Method 绑定初筛（64 个源码文件，含共享头）：291 个在所属类型中有同名声明，13 个初始候选经审阅分别涉及泛型继承、方法名拼接和 WorldTools 的真实缺失接口；其中 WorldTools 已修复。该扫描不证明完整签名/接收者/时序或所有动态绑定已通过。
- 常用包另有 AutoMill（azur.auto-mill）和 Capture（azur.capture）旧二进制。已从 Git 对象 e0fb2c5 找到两者历史源码；40b6661 的 Capture/plugin.cpp 直接包含 ../RouteCapture/capture.cpp。当前原生磨坊实现位于 HomeAutomation/mill_panel.hpp、mill_native.hpp，生产实现位于 workshop_panel.hpp、produce_native.hpp；已对照手动目标、黑白名单、保留数量、自动领取、持续监视和间隔等设置，但完整功能与旧配置迁移仍须继续核对。不得再写成源码从未存在，也不得执行或删除旧 DLL 冒充迁移。SpecialAppearanceandOpacity 是合法包名映射，.cache 是用户状态。
- 本轮修复尚未部署到常用包，未提交/推送/触发 Release。已重新 fetch upstream/main 与 origin/main：分别为 ac059e4、68dc94f；upstream/main 是 HEAD 祖先，upstream/main...HEAD 为 0/241。这只证明当前主线历史关系，不证明全部 PR 功能完成。

| 插件 | 构建/包登记 | 字面 Method 初筛数（非功能通过数） | 核验状态与后续 |
| --- | --- | ---: | --- |
| AlwaysCrit | 已登记：AlwaysCrit | 0 | 真实 detour 离线覆盖原函数先行、本人攻击/间接来源、敌方不改、禁用/无身份/读失败不改及 generation lease 释放；字段 Profile 与游戏内暴击仍待实测 |
| AppearanceTools | 已登记：AppearanceTools | 0 | 原生衣柜、皮肤、背景、试用角色及等级/突破设置路径已审阅；与整合基线 28d959e 的本目录无差异。其合成拥有结果可能影响 SpecialDormOutfit 的每登录快照，组合真实性尚未解决；完整绑定、资源及日服行为未验收 |
| AutoLoot | 已登记：AutoLoot | 4 | 26 项现行生产函数离线检查通过：设置往返、旧五类到四类迁移、交互/散落物/破坏物独立开关、手选奖励宝箱排除、请求预算和非法值；无玩家及禁用路径不借用 Runtime，日服采集未实测 |
| AutoPuzzle | 已登记：AutoPuzzle | 8 | 修复已扩大范围后再次写入失败导致丢失最初范围；保留实际值和未确认写入值，21 项范围恢复与 20 项插件开关/设置/触发清理检查通过，目标重建；解谜和地图时序未实测 |
| AutoShop | 已登记：AutoShop | 0 | 真实回调离线验证超时不重复购买、待购期间设置生效、停止/重启不恢复旧购买；日服响应与完整功能待验证 |
| BackgroundMute | 已登记：BackgroundMute | 0 | 8 项真实 RestoreSessions 路径离线检查通过：多端点分别恢复、部分失败保留及重试、COM 引用按成功释放；未调用系统音量或前台操作。Worker 最终退出时恢复失败仍清空状态的路径未解决 |
| BetterPose | 已登记：BetterPose | 0 | 现行生产绘制/输入路径离线覆盖关窗骨架、选取/拖动关节、冻结原动画与 MMD、整体平移及输入归属；完整动画/日服模型待实机 |
| BossKibo | 已登记：BossKibo | 2 | 共享 RouteCapture 依赖已重建；巡逻、筛选与回执待行为验证 |
| BuffTools | 已登记：BuffTools | 0 | 所有权/选择/设置、原生应用与清理、UI 筛选收藏及公式四组离线合同通过；V2 回调及 120/40 字节值类型的错尺寸拒绝已覆盖；完整日服行为未实测 |
| CameraTools | 已登记：CameraTools | 0 | 修复 Hook 超时丢句柄、清理吞掉恢复失败、FOV/AOI 原值及窗口/清理注册句柄丢失；31 项现行生产函数离线检查通过并重建最终源码，失败保留供重试；真实镜头/切图及日服行为未验证 |
| CaptureBook | 已登记：CaptureBook | 0 | 现行 Catalog 合同覆盖未解析物种/空头像重试、明确不可捕捉及成功项保留；旧夹具硬编码 1.0.1 已改为核对实际 manifest 1.0.3；附近目标/图鉴日服行为未实测 |
| CharacterScale | 已登记：CharacterScale | 0 | 修复有效目标恢复原尺寸读/写失败仍丢原值；仅保留失败项并以 500ms 间隔重试，成功/游戏接管项移除；18 项生产路径离线检查通过并重建，游戏与相机仍待实机 |
| Collectibles | 已登记：Collectibles | 0 | 现行分类/设置及 JP 树木浆果与 15 个 spawner 的离线合同通过；全部采集、伤害来源及日服场景行为仍待验证 |
| CombatTools | 已登记：CombatTools | 3 | 原生能量、潜行、捕捉冷却、被动怪物、冲刺、脱战、光环及 NPC 环路径、筛选和恢复已审阅；代表性 JP 声明匹配。所有权/恢复、服务端行为和完整功能未实机验证 |
| DamageReplay | 已登记：DamageReplay | 0 | 自我/分玩家次数、零伤过滤、怪物接收者及快捷键、Profile 校验和 Hook lease/重入保护路径已审阅；92af7c7..HEAD 本目录无差异。完整 JP 对应、回放归属及池对象时序待验证 |
| DamageStats | 已登记：DamageStats | 22 | 已恢复 target；伤害归属/对账/队友个体/报告功能尚须逐项核验 |
| DormOutfit | 已登记：DormOutfit | 2 | 原生选角/睡衣回退/编队刷新路径已审阅，22 项随包映射与可读 JP 表全部一致；与 ModelSwap 争用 TDUnit.get_model 独占 Hook，组合冲突未解决，卸载外观恢复仍待实机 |
| EasyRotation | 已登记：EasyRotation | 11 | 已以原生 C++ 修正源千代 104001、激活门、子技能采样、前两段取消/后闪/闪A及快速蓄力；英雄扫描、Charging/Loop/伤害排除、逐帧推进、独立排除设置已实现，构建和纯策略合同通过；托管配置遍历与日服行为未实测 |
| EggHud | 已登记：EggHud | 0 | 补上当前资源标签实际使用的 U+00B7 分隔符，9 项现行生产解析检查通过；逐条核对 82 个 spawner，38 个物种名称/简称均匹配，39 个元素标签及 15 个特殊前缀保持；目标重建，图标加载/扫描/HUD 实机未验收 |
| EntityOverlay | 已登记：EntityOverlay | 0 | 现行地图分组/旧配置迁移、筛选持久化、动态蛋/已完成蛋/刷新、跨世界及对象身份隔离合同通过；目标刷新/投影合同覆盖三秒重扫前移除已完成解谜与拾取目标，真实覆盖层/完整功能待验证 |
| EntityTeleport | 已登记：EntityTeleport | 0 | 17 项生产函数离线检查通过：排除本人/过期/无效实体、类别/距离/搜索筛选、身份缺失拒绝、场景/本人/坐标快照、忙碌不覆盖、落点高度及全部设置往返；宿主传送执行、场景切换及日服行为仍待验证 |
| EquipHelper | 已登记：EquipHelper | 1 | 原生饰品/魂灵锁定、解锁、分解保护及发送前复查已审阅；修复最后 config.Stop 失败仍返回 OK。真实宿主原子写入文件锁复现，17 项检查通过，解锁后第二次 Stop 保存保留的原设置；服务端回执与实机未验证 |
| ExplorationTools | 已登记：ExplorationTools | 16 | 分类/选择恢复、旧设置迁移、范围拾取与领奖合同通过；修复 DLL 入口版本与 manifest 的 1.1.12 一致；完整日服行为待验证 |
| FakeUID | 已登记：FakeUID | 0 | JP 相对调用目标入口匹配；本地水印变化与还原待行为验证 |
| FirstPerson | 已登记：FirstPerson | 25 | 修复重新调整参数在 setter 写入前失败时丢失最初相机值；记录观察值及未确认目标值。17 项生产 Override/设置路径检查修前 4 失败、修后全部通过并重建；位置/FOV/可见性实机未验证 |
| FpsUnlock | 已登记：FpsUnlock | 0 | 15 项生产 Apply/Restore 离线检查通过：不限帧/取整、实际原值、捕获失败不写、部分应用及恢复失败重试、改上限不丢原值；配对 JP dump 的静态 getter/setter 形状已核对，实际帧率和时序未实测 |
| FreeFlight | 已登记：FreeFlight | 0 | 16 项生产函数离线检查通过：相机相对方向/对角归一化、前后台和 UI 捕获、左右 Ctrl、非法朝向、运动 lease 的失败保留/成功释放/失效处理；相机绑定、召唤保护、飞行及无碰撞实机效果未验证 |
| GachaTracker | 已登记：GachaTracker | 2 | 修复页内重复误停分页、切账号保存入队失败丢旧记录、Worker 写失败后丢失快照及切回账号读取陈旧文件；13 项数据/状态合同与 12 项真实文件系统回归通过，Stop 写失败返回失败并保留记录供重试；共享回执并发/迟到与日服行为仍待核验 |
| GlobalSpeed | 已登记：GlobalSpeed | 0 | 12 项生产 Apply/Restore 离线检查通过：实际原值、不重复倍乘、游戏暂停/慢动作优先、暂停中延后应用及读写失败恢复；JP Time 静态 getter/setter 形状已核对，实际时间缩放和游戏时序未实测 |
| GodMode | 已登记：GodMode | 0 | 现行 UI/输入合同覆盖默认关窗、可选快捷键、激活切换、UI 捕获期间不触发、停止清理；日服伤害/无敌效果未实测 |
| HomeAutomation | 已登记：HomeAutomation | 9 | 修复语音静音仍开启时关闭奖励屏蔽未立即生效的问题；生产回调回归修前失败、修后通过，独立开关/瞬时快捷键/旧语音代际拒绝通过，目标重建通过；完整功能与实机仍待复验 |
| HomeInventory | 已登记：HomeInventory | 0 | 已恢复 pet_dna.json 共享资源，构建包与源码逐字节一致；导出/放生待行为验证 |
| HomeKiboPlanner | 已登记：HomeKiboPlanner | 1 | 原生奇波/建筑/牧场扫描、带权分配、容量与返还偏好、站点请求及回执验证路径已审阅，5 项设置保存路径保留；代表性 JP 请求声明匹配，表 ID/天赋评分和实际调度未全面验证 |
| KeepOneHp | 已登记：KeepOneHp | 0 | 现行类别与清理合同、构建及 i18n/Profile 检查通过；完整动态绑定、多人归属和日服效果仍未实机验证 |
| KiboOrganize | 已登记：KiboOrganize | 0 | 现行生产 PassesFilters 的来源箱/物种/元素/等级组合及 10/11 级边界合同通过；实际整理请求、回执与全部设置仍待验证 |
| KiboRelease | 已登记：KiboRelease | 0 | #256 原生串行锁定/解锁、独立价值评价与剧情唯一/牵绊保护已接入，27 项放生保护合同通过；实际批量请求、回执与网络时序仍待验证 |
| LuaConsole | 已登记：LuaConsole | 0 | 保留用户明确操作的控制台；32 项现行生产路径离线检查覆盖路径保存、Worker 读取、UTF-8/大小限制、并发读取中取消与过期结果拒绝、Stop 刷新。未执行游戏 Lua VM；取消不代表中断已运行脚本 |
| MapMarkers | 已登记：MapMarkers | 15 | 历史类别、JP 奇波及扫描预算合同通过；现行接口 44 项离线检查覆盖导航提交/拒绝、地图/类别/完成筛选、拾取入队、快照/取消、设置往返和 #261 弹窗关闭期限调度。实际传送、跨图完成、回执、图标及游戏 Lua 弹窗调用未验证，未修改生产实现或根目录未跟踪 DLL |
| ModelSwap | 已登记：ModelSwap | 1 | 原生模型分类、游戏名称/路径回退、原数组准备、加载暂停及编队恢复路径已审阅；与 DormOutfit 争用同一独占 Hook，不能称两插件可同时完整生效；分类/动画/编队仍待实机 |
| MoveSpeed | 已登记：MoveSpeed | 0 | 已审阅原生方法、设置和生命周期；18 项直接生产路径离线检查通过，覆盖完整所有权链、本人/全实体选项、禁用不读、嵌套作用域、地面保留 Y、飞行缩放 Y、跨线程透传及 lease 拒绝；未验证真实 Vector3 返回 ABI、全部绑定或日服移动效果 |
| NoCameraFade | 已登记：NoCameraFade | 0 | 修复 Unity 存活查询失败被误判销毁并丢弃原值/GC handle；13 项生产路径回归修前失败、修后通过，保留查询失败项、确认销毁才释放、恢复不覆盖游戏新值；9 个 Single 字段及 Object 方法形状与 JP dump 匹配，镜头效果未实测 |
| NoSkillCD | 已登记：NoSkillCD | 0 | 现行 upstream_no_skill_cd_contract 验证实时实体列表、无效句柄、奇波Q、坐骑能量/充能/闪避、停止、元数据不兼容和调用故障通过；旧 fixture 对私有回调启停的假设不适用，日服仍未实测 |
| PartsHide | 已登记：PartsHide | 2 | #267 c9b2e4d 的 UV 细分/身体分类已接入原生 C++，保留分类后分页和不同细分模式的保存记录；修复 forearm 误匹配 ear。22 项功能/设置/UI 与 27 项网格故障/清理检查通过并重建；GPU 通道、完整精确遮罩和实际渲染仍待验证 |
| PerformanceTuning | 已登记：PerformanceTuning | 0 | 已恢复 target；阴影恢复/读取失败不写、清理失败保留原值、调度间隔变化、手动/自动合并、强制 GC 独立设置及失败区分合同通过；优化收益及日服行为未测量 |
| PlayerCoords | 已归档，不构建 | 0 | 历史明确归档于 5e239c1，坐标由 PlayerTeleport 展示；常用包仍有旧包，未删除 |
| PlayerTeleport | 已登记：PlayerTeleport | 0 | 保存点快捷键/地图隔离/导入导出/冲突回退/重排重载/删除清空，以及试炼单人不一致/联机/异图/加载/完成合同通过；真实传送与导航待日服验证 |
| Radar | 已登记：Radar | 2 | 已恢复 target，保留原 /EHa 与 PCH 例外；现行合同覆盖日常/常规分层、摄影依赖/回放掩码、场景切换清理、蛋/宝箱重现、稠密排序稳定性和筛选来源身份；完整扫描/回放与日服效果待验证 |
| RarityScan | 已登记：RarityScan | 6 | 现行生产分帧扫描 100 个对象恰好一次的合同通过；真实世界扫描、捕捉重试与日服行为仍待验证 |
| RouteCapture | 已登记：RouteCapture | 21 | #274 待机点流程差异已审阅；导航/跨图/采集/回执待行为验证 |
| SpecialDormOutfit | 已登记：SpecialAppearanceandOpacity | 45 | 包名 SpecialAppearanceandOpacity；修正迁移入队在窗口创建前执行、Stop 拒绝残留 Hook、释放前失效 owner。38 项直接生产 Poll/Clear/Start/Stop 合成行为检查通过并重建；12 项 Python 源码断言不计入行为结果，真实持有快照/换图/网格仍待验证 |
| SpecialKiboMarkers | 已登记：SpecialKiboMarkers | 0 | 实际 MarkerControls 合同覆盖上游默认、定时显示、刷新、旧修饰键转换、释放重载与设置保留；地图实际标记待日服验证 |
| StatusBar | 已登记：StatusBar | 0 | 21 项生产函数离线检查通过：12 项开关/位置/间距恢复、保存合并、拒绝调度与写失败保留、Stop 最终保存，测试自有线程通知/join；未启用硬件采样、覆盖层或实际窗口 |
| StoryTools | 已登记：StoryTools | 7 | JP Profile 入口、现行剧情起止/暂停/切段时序、救援隔离和不可验证状态阻止自动行为的离线合同通过；旧 SafeGuard 测试已不适用（d06f610 替换），不恢复过宽拦截；完整日服行为待验证 |
| TrialKibo | 已登记：TrialKibo | 27 | 19 项现行原生代码离线检查覆盖独立物种/天赋/六维/基因/设置往返、越界拒绝、基因位置、内存表优先/刷新不覆盖未保存项、隔离小文件实际落盘；旧 trial_contract 依赖已移除接口，未为迁就夹具恢复旧实现；生成/编队/骑乘等实机功能待验证 |
| UnityDump | 已登记：UnityDump | 2 | 导出控件/过滤/路径、设置恢复、Game 采集到 Worker 文件输出及清理路径已审阅；未涉及加密输入或恢复内部实现。目录绑定完整性、导出正确性和取消/文件故障仍待验证 |
| WorkKibo | 已登记：WorkKibo | 0 | 共享 RouteCapture 依赖已重建；评分、捕捉与待机路径待行为验证 |
| WorldTools | 已登记：WorldTools | 19 | 修复 JP 已裁剪 Queue.Synchronized，改为已存在 ConcurrentQueue<Object>；目标重建通过，自动钓鱼回调待实机 |


### 本轮继续核验补充（2026-12-19）

- 再次通过标准全量 RelWithDebInfo 构建、全插件 i18n/Profile 检查；随后重建 EasyRotation、DamageStats、ExplorationTools，三个 DLL 入口版本已与 manifest 一致。使用公开 SDK 插件握手及宿主实际验证合同，在独立进程逐一读取全部 56 个自编译 DLL 的入口：当前 ABI、ID、名称、版本、必要生命周期回调、空/短 descriptor 检查全部通过；没有调用 on_load/on_start，也未连接游戏，此项不代表功能实测。
- 新增复验已通过：源千代取消、蓄力形状、37 项防御、56 项轮转、22 项装备/家园整合、17 项家园调度、磨坊确认、生产订单、路线设置、地图扫描预算、探索设置恢复/拾取/领奖、奖励窗口、商店防重复购买、性能设置恢复、KeepOneHp 类别与清理、27 项放生保护、伤害接收者独立设置、剧情时序/救援隔离/未验证状态阻止自动动作。仅列实际通过的合同，不扩写为整个插件通过。
- 旧 fixture 的失败不得掩盖：story_guard_contract 引用 d06f610 已替换的 SafeGuard；homeinventory_plugin_contract 依赖已移除的嵌入脚本命名空间，不为通过旧夹具恢复被替换行为。buff_tools_native_contract 已按现行公开 V2 API 完成迁移，并独立覆盖 121/41 错尺寸拒绝与 120/40 正确尺寸接受；BuffTools 所有权/选择/设置、原生应用与清理、UI 筛选收藏及公式四组离线合同均通过，仍不等于游戏内验证。
- HomeAutomation 奖励屏蔽关闭原先错误依赖语音设置，导致语音静音保持开启时奖励屏蔽窗口没有立即关闭；已在 SetMute 修正，生产回调夹具修前失败、修后通过，并重建 HomeAutomation。独立奖励/语音开关、瞬时快捷键与过期语音代际拒绝均已覆盖。之后重新核验 56 个构建包与 56 个实际 DLL 入口通过，尚未部署。
- 另外通过的离线合同：Collectibles 分类/设置/JP 树木浆果及 15 个 spawner、RarityScan 分帧 100 对象恰好一次、FeatureHotkeys 按下/保持/修饰键/捕获/快照、InputService 焦点与代际取消，以及 HomeInventory 现行原生放生天赋/自定义筛选/不确定回执/UI 路径；范围以各合同为限，不扩大为所有插件实机通过。
- 已重新枚举远端 129 个 PR：101 merged、17 open、11 closed-unmerged，并刷新全部 PR head。新出现 #277–#281 的 ref；#278/#279/#280 已在当前历史，#277 的数字阈值实现已在当前原生 RouteCapture/WorkKibo/BossKibo 源码，仍须按行为保留差异，不能整树覆盖本地 UI 扩展与任务传送激活校验。
- 新 #281（4a7a188）新增 KiboSkillAuto，包含约 2,714 行 Lua 业务逻辑；当前未移植、未登记生产 target，不把它当作第 57 个已完成插件，也不直接合入 Lua 运行时。必须继续拆分功能、核对现有原生能力和 JP 可读证据后处理。全量逐功能审阅和游戏内验证仍未完成，本轮不能报告全部 PR/插件完成或触发 Release。

### 后续源码复核与修复（2026-12-19）

- GachaTracker：gacha_data.hpp 的 Merge 原先把本页新加的重复行也标为 known，Step 因而可能误停增量分页。现已区分已有记录和本页去重。plugin.cpp 的 SwitchAccount 原先在 Worker 拒绝保存入队后仍清空旧账号记录，现保留旧账号状态并让既有失败重试路径重试交接。13 项直接调用生产函数的离线检查先复现失败、修后通过，覆盖记录去重/快照/往返保存、自动抽卡观察、账号隔离和入队失败；不等于实际网络或磁盘故障恢复验收。
- GachaTracker 后续落盘修复：Worker 写入前保留每账号不可变快照，仅在成功后移除；Stop 合并失败快照、被取消的排队保存及当前未保存记录，逐账号写入，失败返回 FAILED 并保留快照供后续 Stop 重试。切回账号的 Load 优先读取 Worker 保留的最新快照，避免用陈旧文件覆盖尚未成功保存的数据。12 项真实文件系统回归修前失败、修后通过，覆盖 Worker 写失败后的最终写入、Stop 失败状态与重试、最新排队记录优先、多账号隔离及切回账号；没有新增后台重试框架。
- GachaTracker 仍有明确缺口：当前可读 JP dump 的 Protocal.Cs.SCGachaHistoryNtf 只有 items/totalCount/nextCursor/hasMore，没有账号或请求序号。现行 gacha_native.hpp 共享 GachaManager 回执槽的并发、取消后迟到回执尚未验证；不能因保存保护修复就标为已解决，也不能据此推断游戏重加载原因。
- CharacterScale：plugin.cpp 的 RestoreAll 原先读写恢复失败后仍清空全部原始尺寸，导致下次无法重试。现只保留失败项，成功或游戏已接管的项立即移除；禁用后的重试沿用 500ms 间隔，不每帧重写。18 项真实生产路径检查先复现失败、修后通过，覆盖读/写失败、重试、限频、非均匀缩放、无重复倍乘及游戏值优先。沿用既有 NOT_FOUND 释放规则；宿主 TransformResolve 的该状态也可能来自临时无法解析，不将其描述为已证明对象销毁。相机与实机仍待验证。
- 本次新通过的其他生产代码离线合同：AlwaysCrit 的原调用顺序、本人/间接来源限制、敌方/禁用/无身份/读失败不改以及 lease 释放；PartsHide 的按服装设置隔离、旧子组匹配、显式组优先、JSON 持久化与非法值拒绝；BetterPose 骨架与拖动交互；CaptureBook 未解析目录/空头像重试；PlayerTeleport 保存点快捷键及试炼状态；SpecialKiboMarkers 显示计时/设置；GodMode 控件与输入归属；MapMarkers 历史分类/JP 奇波/独立筛选；PerformanceTuning 调度和 GC 独立设置。PartsHide 离线编译出现既有 preview.hpp 的 int 到 float 警告，不为此改动生产行为。完整功能与日服实机仍未结案。
- CaptureBook 旧夹具仅因硬编码版本 1.0.1 失败；已核对实际 manifest/入口均为 1.0.3，并把夹具改为读取 manifest 后通过，未为迎合旧夹具降低生产版本。相关夹具仍只在 .temp/，不得提交。
- AutoMill 历史配置 ID 为 auto-mill-settings，当前原生磨坊为 home-automation-mill；相同设置字段不证明跨插件配置已迁移，目前未发现自动迁移入口。Capture 的历史入口在 40b6661 直接包含 RouteCapture/capture.cpp；仍须核对普通捕捉行为及旧配置，不能只凭共用源码判定完整迁移。保留常用包旧 DLL 和用户状态。
- GachaTracker 与 CharacterScale 已按标准预设分别重建，两个插件的 i18n/Profile 检查通过；随后重新执行 56 个自编译包校验与 56 个实际 DLL 入口合同，全部通过。此后检查暂存区仍为空，没有部署、commit、push 或 Release。构建 Core 与常用包 Core 哈希不同，不能声称当前整包产物一致；尚未核对其差异来源，不凭哈希差异推断 ABI 不兼容。
- NoCameraFade：IsAlive 原先把托管调用异常、空返回或无法 unbox 都当成 false，ApplyOwned/RestoreOwned 随之丢弃原始阈值和 GC handle。现区分已确认存活、已确认销毁、查询失败；查询失败保留所有权并让现有 Update/Cleanup 路径重试。13 项直接生产路径回归修前失败、修后通过，覆盖三类查询失败、再次恢复、确认销毁、游戏新值优先及应用期间的所有权；目标重建、i18n/Profile 检查通过。
- FpsUnlock 的 15 项、GlobalSpeed 的 12 项、FreeFlight 的 16 项与 EntityTeleport 的 17 项生产函数离线合同通过，覆盖范围见上表。这四个插件未为通过验证修改生产代码，也没有连接游戏。现有配对 dump 中 UnityEngine.Application/QualitySettings/Time 的静态 getter/setter，Object 的 op_Implicit 和三个参数的 FindObjectsByType，以及 CameraColliderMain 的 9 个 Single 字段形状已核对；这些路径不依赖外部解包资源。声明匹配、回调行为与实际游戏效果分别记录，不据此覆盖其余绑定和所有功能。
- 本轮专用复验入口：.temp/gacha_state_contract.cmd、.temp/gacha_write_contract.cmd、.temp/charscale_restore_contract.cmd、.temp/camera_fade_restore_contract.cmd、.temp/unity_setting_contract.cmd、.temp/movement_plugin_contract.cmd、.temp/plugin_behavior_audit.cmd、.temp/plugin_entry_contract.cmd；构建日志为 .temp/gacha-audit-build.log、.temp/charscale-audit-build.log、.temp/gacha-camera-audit-build.log。配对 dump 声明复核入口为 .temp/audit_unity_dump.py。夹具、日志和测试产物只供本机复核，不作为版本管理实现或实机通过证据。需要撤销本轮修复时只反向撤销对应源码差异并重建，不整体还原含其他工作区改动的文件，也不创建备份副本。

### 三项收尾前的全量核对历史快照（2026-12-19）

- 本次按全部插件进行一次全面核对；以后按每次合并和共享依赖实际影响范围核对，保留既有功能、游戏数据来源及原生 C++。单插件之外还须检查共享 Hook/回执槽、清理/最终保存及合成数据之间的影响。本节是三项收尾前的历史快照，最新进展以第 1 节本轮三项收尾状态为准。
- CameraTools 最终源码重建及 31 项生命周期检查通过；EquipHelper 最终保存失败返回值修复，17 项真实宿主原子写入/锁文件检查通过并重建；FirstPerson 的 17 项原值所有权检查通过并重建。StatusBar 21 项、LuaConsole 32 项生产路径离线检查通过，后两者没有为验证修改生产源码。
- PartsHide 正常读取后的 Dispose 失败仍向上传递，异常期间释放失败不覆盖原始错误，也不重复释放；新增回归修前失败、修后 27 项全部通过。PartsHide 与 SpecialDormOutfit 最终构建及 i18n/Profile 检查通过。既有 preview.hpp:86 的 int→float 警告仍在，不将其写成已修复。
- 最终两个插件重建后，56 个构建包及 56 个实际 DLL 入口再次全部通过；入口验证不调用 Load/Start，不代表完整功能或游戏验证。本轮新修复尚未部署常用包，没有 commit、push 或新 Release。
- 最新远端刷新：HEAD/origin/main 为 68dc94f，upstream/main 为 39c039f；祖先检查退出码 1，upstream/main...HEAD 为 12 / 241。merge-tree 只读预演有 42 个冲突通知，未修改工作树且不是实际合并，不能沿用此前 0 behind 的历史结果。
- 当前 PR 快照为 129 项：113 merged、5 open、11 closed-unmerged；#267 head c9b2e4d、#273 head 646a22b、#281 head 3df2634。129 个 API PR head 与本地 refs 逐一对比均一致，但抓取 ref 不等于功能合并。两个已删除源仓库仍返回 404。#48 历史 merge object 8d9bed0 及 #139 源分支新头 7c5df2a 已补取；#48 不属于当前 upstream/main 祖先，但其中 18 项繁中改动均在当前源码，不能再写成本地缺失。
- 旧 PR 源分支后续变化另作差异核对，不因 PR 已关闭就忽略，也不把其分支所有历史重复合入：#204 当前源头已在 HEAD；#139 的 Collectibles 和 AutoLoot 两项功能提交已在 upstream/main；#84 工坊运行中选项更新/满队列停止路径已存在，57 项繁中名称在当前共享 names.json 全部一致；#46 的三秒找怪时限已独立为 kCatchSearchMs，保留 20 秒服务端事务等待，不能把两种等待混改成三秒。#2/#14/#17/#21 的现行替代实现及相关功能合同沿用前文核对，仍不等于整条源分支历史已 merge。
- 上游 UI 输入 12d9053 和 presented-window 行为已在 HEAD，保留本地 ConsumeHostUiRestored 通知及 UI 尾部扩展；发布脚本保留插件目录存在即校验 DamageStats 图标的更严格本地条件，不能退回 ZIP 存在才校验而漏报缺资源。其余插件冲突仍需实际审阅合并。
- 明确未完成：上游 12 提交的真实 Git 合并；#281 全功能原生移植；DormOutfit/ModelSwap 的 TDUnit.get_model 独占 Hook 冲突；外观持有快照与 AppearanceTools 合成结果的组合真实性；GachaTracker 共享回执/取消/迟到；BackgroundMute Worker 最终恢复失败退出；旧 AutoMill 配置迁移及 Capture 行为对等。单项通过不得覆盖这些缺项。
- DamageStats 全伤害归属/报告、完整 EasyRotation 托管遍历/时序、HomeAutomation 全功能、RouteCapture/WorkKibo/BossKibo 请求时序及其余插件游戏行为仍有缺口。周期性游戏重新加载/网络进度条卡住的根因未被离线检查证明，不能归因或声明已修复。
- UI 文档的 x64 完整表大小从过时的 472 修正为 496；现行 ui.h 的 combo/三个尾部接口偏移和总大小已编译期核对，没有变更 ABI 或重复增加接口。MapMarkers 现行接口 44 项检查通过，#261 仅验证尾随弹窗期限的调度，未执行真实 Lua 调用；RarityScan 直接 Update 的三秒查找/重试上限合同重新编译运行通过，20 秒事务窗口保留。
- 本轮复核入口在 .temp/：parts_feature_contract.cmd、partshide_mesh_contract.cmd、special_dorm_lifecycle_behavior.cmd、movespeed_owner_contract.cmd、statusbar_luaconsole_contract.cmd、equip_stop_contract.cmd、firstperson_override_contract.cmd、camera_lifecycle_contract.cmd、build_mapmarkers_latest_contract.cmd、build_rarityscan_deadline.cmd。夹具/日志不提交；可读 JP dump/表路径沿用第 4 节，本轮没有重新解密或生成 dump。

### 本轮上游同步与插件、启动器修正（2026-12-22）

- 已从 upstream/main 获取并真实合入 82dfb724（PR #308）。merge 提交 c2ec6d7 建立祖先关系，随后 efbf44d 恢复本地原生 EasyRotation C++ 实现并保留上游 1.2.1 版本。Lua 资源继续删除，不把 Lua 壳覆盖原生实现。
- EasyRotation 继续使用日服动态时间线，不恢复固定命中帧；运行时仅允许 Z 子段 0、3 进入补火/尾击路径。阶段列表的静态 SupportsRefill 不能替代运行时子段门槛。已重跑 er288_flow，137 项离线检查通过，未进行游戏内验证。
- AutoShop 不再把 goods.specialPrice 当原价或计算折扣，因配表与 dump 证据只支持角标文本链。Home 与 Treasure 货币 103 的余额读取合并为一次并共享显示，保留每件商品购买前余额复核。
- HomeAutomation 已移除自动结算，接入请求独立托管回调与唯一卖箱条目的 ID、GUID、数量核对，确认后暂停交由用户手动结算；超时、发送结果不明或不匹配进入 review，禁止自动重试。四组直接生产路径合同通过，含 Game cleanup 两个 GCHandle 释放。配对 dump 仅证明声明，实际交易/回调时序未实测。
- #174 最新 PR head 92fce35 本身不含 PNG，但本地历史和常用包仍有 739 张 icons 与 99 张 prices，来源和再分发授权未确认，暂不宣称资源安全发布。

- 当前再次刷新 145 个 PR（126 merged、12 closed、7 open），相对 .temp/pr-current.json 初查只见 #308 状态与 #312 head 变化，#312 最新 3c9e8b9 的启动器增量已移植。开放状态不阻断交付，选择性移植不宣称 PR 已合并。
- #305 的材料选择、木炭软硬木、加工建筑与配方和元素粒货币读数已由本地动态 Catalog/Discover/ProductCard/ApplyChoices 覆盖，保留递归生产，不引入 PR 的硬编码表；烹饪任意品质选项已补齐，默认关闭、持久化，优先选材料足够的最高实际品质，自定义材料经 CalculateProductIdFromSelects 回查实际产物；四组合同覆盖固定模式、缺品质/材料、自定义产物与旧配置恢复。未采用其泛奖励管理器/页面 Hook 与缓存他人回调的 SellHook，保留限定家园范围的屏蔽与独立托管回调，避免扩大影响及未释放 Hook。选择性移植不等同整份 PR 合并。
- #312 启动器最新 helper 增量已移植，保留 ASCII TEMP/TMP、按变量名排序环境块，并探针验证首选临时目录写权限后回退。直接提取生产 helper 的独立合同 44 项通过，cabbird_launcher 重建通过；未启动游戏，亦不涉及游戏资源/dump 绑定。
- AutoShop 新页签/配置恢复及原有超时、余额保留、动态勾选、停止清理五组合同重跑通过；HomeAutomation 奖励/语音独立开关和收获 8/8/1、延迟回执等回归重跑通过。全量 i18n（既存未用 key 提示）、Profile 检查、标准全量构建通过，最终 HomeAutomation 另行重建通过。
- 最终干净临时安装与常用包均为 61 插件，61/61 descriptor 握手、1242 包文件/资源字节核对通过，Core 无 TLS，5+1 外观与三个旧额外插件保留。105 项用户/旧包文件快照中 102 项未变，启用配置、窗口状态与性能日志发生变化；安装清单未写入这三路径，保留当前文件，不声称全部用户状态哈希不变。游戏内验证、实际回调和交易行为未执行。
- 交付源码提交 6640072 已普通快进推送 origin/main（远端旧头 2aca205），推后 upstream/main 为 origin/main 祖先，计数 0 / 265。新标签 v1.6.13 指向同一提交，标签 Windows Actions 50872940397 已触发（最近 queued），main 50872903193 正在构建；不将触发写成 Release 已成功，按用户要求不等待。
