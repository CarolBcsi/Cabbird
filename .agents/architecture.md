# 架构与所有权地图

## 蓝源日报的地图模块

SpecialKiboDaily 的单个入口和 Localizer 持有 SpecialKiboMarkers 的原生 markers::Module。独立入口只存档。加载时核对旧包冲突和当前分区的唯一 Profile，按同一 generation 管理热键、HUD 和扫描清理。Game 调用 Update，原自动入图、手动、暂停和停止逻辑只运行一次。完成或部分完成时提早进行下一次普通日报读取，HUD 数量、图标变化和扫描进度都不产生捕捉或死亡。Render 使用值快照和本图当日分组，只在地图或日报内容变动时更新缓存。共享压缩与持久化由原 Worker 负责。

## 每帧数据与窗口资源

- AzurUnityAdapter 的 Game 线程写入下一帧缓冲，发布时与读侧快照交换。相机工作值与已发布状态分离，实体直方图、示例和相机数值文本只在诊断读取时生成，投影、实体和玩家数据仍按游戏帧发布。
- UiResourceRegistry 在登记与撤销租约时同步维护按作用域排列的句柄。渲染准备只取资源种类与句柄，窗口组查询和完整快照沿用同一索引。同一帧复用临时列表。附属和内嵌后端按租约核验实际所有者和代际，再取得不含名称的绘制状态，完整诊断接口不变。资源所有权、代际、后端有效性和重试检查仍由宿主负责。
- 状态条由 Game 写入更新间隔，Render 消费，硬件读数在 Worker 按玩家选择采样。伤害悬浮榜可用总览，打开明细后由 Game 发布同一战斗的完整快照，归档使用完整数据。家园照料数量由页面请求，自动化命令、回执、快捷键和活动任务不依赖菜单开关。

## 原生整合与统计边界

SpecialKiboDaily 在本地共用 GachaTracker 的同步、持久化、名称和界面代码，仍使用一个宿主实例和 Localizer。原独立包仅保留源码，不得同时注册两个抽卡请求者。旧包仍在时不发相互竞争的请求。原始账单留在本机，导入不能作为分享的证据。每服每角色各有独立奇波、抽卡和拆封回执。上传不改变采集进度，只有服务端确认的修订能推进已确认量。抽卡累计 50 抽跨日判断，拆封按已结束日合批。网站展示标注观察口径，避免把候选数量、观察时间或非独立样本当作官方概率。

## 2026-12-28 上传规则更新（取代下文旧的冻结及统一日结规则）

用户原话“上传完的时候也会继续统计”“五十抽及以上的才会自动上传”。蓝源日报按服区和角色区分三类分享，奇波只自动补传有实际记录的已结束游戏日，未玩、空白及已确认的相同数据不发。首轮抽卡读取可核实的完整历史，以后按本角色新增抽数累计，满 50 抽自动发送，跨天累计。记忆拆封独立计数，不能当抽卡凑阈值。手动可提前发当前结果并继续统计，允许之后再玩或抽卡。保留确认的进度和待重试批次，失败不能推进成功位置，重启及跨日不重复。分享仍可关闭。精确流水、身份、时间不上传。测试关闭分享、重试、跨日、未玩、重复同步、49/50 抽和强制上传后续玩。


附属透明窗口使用 src/ui/platform_host.cpp。关菜单保留 HUD 和输入，隐藏不等于停用。只有没有绘制列表且已成功清空时才跳过重复提交。设置 [Platform] SoftwareRendering=1 仅让附属窗口的 D3D11 设备使用 WARP，游戏自身设备、嵌入后端和独立预览不变。桌面合成仍依赖 Windows 显示栈。

日报只读取分服角色档。成功捕捉回执与入仓详情按个体配对，普通库存差异不计为捕捉。大地图首批按地图独立去重。沿用敌人死亡通知，辅以探索工具的 EntityManager.IsEntityDead 复查，上一批次记录大地图实体 ID、UUID、物种和变种，下一批次复核 IsEntityDead。句柄尚在时必须核对 UUID，已离开列表仍须有游戏死亡标记。两路共用死亡明细去重。捕捉成功时用 SCCatchPet.tarId 与死亡实体 UUID 双向排重，捕捉回执先到则拦截死亡，后到则撤销同一实体的死亡与观察计数。身份仅保存在本机当日，地图点位与实际实体分开。来源 7 按物种与变种汇总，无死亡证据不补录。

## 蓝源日报的社区统计边界

宿主只通过已启动适配器的 Profile 证据绑定客户端名。`cabbird.profile` v1 表尾可选的 client 在 Lifecycle 或 Worker 返回只读视图，不新增插件专用偏移或空 Profile。旧表仍接受原有 load。客户端名不标识具体区服或玩家。

SpecialKiboDaily 独立于 telemetry.cabbird.com 的启动器及插件使用记录。社区报告以已告知、未关闭、已验证服区、游戏时钟同步及确定的站点为前提，游戏内的本地记录和个人标识不得进入上报载荷。按日和账号生成独立随机报告编号，常规上报在可修订期内以较新修订替换整份统计。旧版无 mode 的提前快照只认相同重试。新版本手动进度使用 mode=1，按编号和递增修订替换累计内容，按服区 04:00 后才进匿名汇总，不把同步次数计作玩家数。服务端与网页独立放在 services/kibo-daily，使用原生 C++、HTML/CSS、数据库，数据库密码只属于托管环境，游戏包不携带网站、数据库和敏感配置。

日内累积地图与现场的特殊遇见、捕捉入仓、确认目击击败三条独立证据。Game 域读取客户端已有的地图表与现场实体，地点、个体和刷新身份仅本机去重。观察不能填入个体资质。只有捕捉或孵化完成才可加入原始资质、皇冠、六维和闪光彩色词条。普通捕捉只进单独的分物种资质统计。孵化按已配对原蛋、缺原蛋、推定分开，按实际原蛋词缀分析，同名不同编号不能合并。每服用同步时钟 04:00 换日。本机长期个人汇总与匿名上传分离。奇波自动模式下当前日只在本机统计。服区、时钟和角色基线就绪后新档默认匿名分享，保留历史关闭和目标变更限制。手动上传当前奇波汇总须确认，完成后继续采集，不能丢弃仍未配对的捕捉和孵化回执。Worker 平时上报昨天，恢复开启或重连时合并补传全部已封且未成功的游戏日，在日期和体积上限内错峰分批，按日报幂等、成功不复送。界面只读已发布的历史快照，Worker 负责本机存取。压缩由 Worker 使用已有 miniz 输出 zlib 包装的 deflate，服务端限长解压后校验原合计与类型。网页和服务端口径同步，野外特殊占比不得混入普通。

## 运行时形态

```mermaid
flowchart TD
    Game["AzurPromilia / Unity 进程"] --> Proxy["Launcher / 手工映射"]
    Proxy --> Core["Cabbird.Core"]
    Core --> Session["RuntimeSession"]
    Session --> Graph["ServiceGraph"]
    Session --> Dispatch["Lifecycle / Worker / Game / Render Dispatcher"]
    Graph --> Platform["Windows 平台服务与诊断"]
    Graph --> Plugins["插件宿主与 PluginScope"]
    Graph --> Profile["Unity 桥与 AzurPromilia Profile Runtime"]
    Session --> Render["D3D11 Bridge 与 UI"]
    Profile --> Services["版本化 Unity SDK 服务"]
    Plugins --> Services
```

生产组合根是 `src/app/core_main.cpp`；`RuntimeSession` 管理进程生命周期，`ServiceGraph`
管理依赖顺序。Bootstrap 只负责将 Core 安全带入进程。插件宿主、Renderer、Unity Adapter 和
Repository Worker 都是由 Runtime 服务声明的并列所有者，彼此不能形成嵌套所有权。

生产组合根的 Unity 配置与兼容证据转换位于 `src/app/unity_runtime.cpp`。

## 模块契约

| 区域 | 负责内容 | 可依赖 | 禁止依赖 |
| --- | --- | --- | --- |
| `src/launcher/manual_map.cpp` | 手工映射和 Core 启动 | Win32 Loader、Bootstrap ABI | 游戏 Profile、Hook、插件、UI |
| `src/launcher/configuration.cpp` | 启动器配置、游戏位置发现 | 文件与 Win32 配置接口 | 游戏对象、插件生命周期 |
| `src/launcher/mod_library.cpp` | 启动器 Worker 管理 MOD 资源与按需读取目录，UI 只消费快照 | ReliableStorage、路径与 ZIP 校验、注入的元数据读取函数 | 执行包内容、第三方加载器、游戏进程或 Core 依赖 |
| `src/runtime` | Session 状态、ServiceGraph、停止信号、Dispatcher | 平台抽象 | Unity / 游戏布局、渲染细节、插件实现 |
| `src/services`、`src/platform/windows`、`src/diagnostics` | 日志、存储、内存、Pattern、Pipe、Crash | Win32 和 Runtime 合同 | 游戏策略、插件行为 |
| `src/game/unity` | Profile 解析、服务注册、帧时钟、只读元数据解析 | 已验证的平台/Runtime 服务 | AzurPromilia 专用偏移、包管理策略 |
| `src/game/azur` | 具体适配器、游戏快照、玩家绑定与 Profile 运行时 | Unity Adapter、Unity Profile | 生命周期所有权决策 |
| `src/plugin` | Manifest、包内 Profile、依赖、Scope、generation、热重载 | SDK 合同、Runtime 服务 | Renderer 后端内部、固定游戏地址 |
| `src/render/dx11`、`src/ui` | SwapChain/输入/UI 与绘制服务 | Render Dispatcher、受控 Hook、插件只读快照 | 包 I/O、DLL 加载、同步 Game Update |
| `src/repository` | 签名 Index、网络 worker、staging、回滚 | Worker/Network、validator | 游戏对象、渲染提交、插件回调 |
| `include/cabbird/sdk` | 稳定公开 C ABI 与 C++ wrapper | 版本化公开合同 | 宿主内部类型 |
| `include/cabbird/plugin_support` | 内建插件共用的 JSON 配置与 Azur 实体辅助 | 公开 SDK、nlohmann JSON | 宿主内部类型 |

内建插件的源目录、CMake target 与包名统一采用 PascalCase，在
`cmake/CabbirdBuiltinPlugins.cmake` 登记。通用保存队列与窗口封装分别位于
`include/cabbird/sdk/config_save_queue.hpp`（`cabbird::sdk::ConfigSaveQueue`）和
`include/cabbird/sdk/plugin_window.hpp`（`cabbird::sdk::PluginWindow`）；仅依赖标准库与公开 SDK。
`include/cabbird/plugin_support/spatial.hpp` 保留依赖 JSON 的 `ConfigStore`，并以
`cabbird::plugins::Window` 别名使用 SDK 窗口；游戏专用实体访问位于同目录 `entity_position.hpp`。

## 线程域契约

| 域 | 允许工作 | 禁止工作 |
| --- | --- | --- |
| Bootstrap | 解析导出，在 Loader Lock 外启动 Runtime | 长循环、插件回调 |
| Lifecycle | 服务/插件状态转换、热重载提交、停止 | 直接读取游戏对象、提交 D3D11 命令 |
| Worker | 解析、哈希、扫描准备、Repository 网络 | 使用仅在 Game/Render 线程有效的指针 |
| Game | 已验证 Unity / IL2CPP 更新与快照刷新 | 包发现、同步文件 I/O |
| Render | Present/Resize、ImGui、纹理上传、插件 Draw | DLL 加载、Profile 扫描、阻塞生命周期工作 |
| Diagnostics | 解析请求、采集只读快照、投递 intent | 直接修改 Game/Render 状态 |

Dispatcher 任务必须携带 owner、generation、取消状态和 in-flight lease。禁止在持有
ServiceGraph、Catalog、Scope 或 HookManager 锁时调用插件代码。Render 只能读取快照并投递
Lifecycle intent，不能拥有插件加载过程。

Game Dispatcher 由组合根绑定到 Unity Adapter 的独立帧入口，存活至 Profile 停止；
UI 清除插件 tick 回调不能切断该泵。插件需要停用恢复时注册 `cabbird.game-lifecycle`：
先冻结普通回调、禁 Hook 并排空租约，再在 Game 域持生命周期租约运行清理，最后执行
Lifecycle Stop 与卸载。清理失败或超时仍按 generation 隔离，不能提前释放 DLL。

## 变更规则

- 新增 Unity / 游戏地址、布局或能力：必须更新活动 Profile、resolver/validator 覆盖、不可用/降级
  行为和 Adapter 层验证。
- 新增 SDK 字段：必须保持 C 内存布局，使用 `struct_size` 或新的版本化服务表；同步更新 C/C++
  使用方验证与 ABI Snapshot 基线。
- 新增插件资源（Hook、Subscription、Task、UI、Texture、Patch、IPC）：必须登记到 Scope ledger，
  并在 DLL 卸载前撤销。
- 新增会改变宿主状态的 UI 操作：只能向 Lifecycle 投递 typed work，不能在 `Present` 执行发现、
  磁盘访问、插件重载或网络工作。
- 新增 Repository/Update 路径：必须放在可取消 Worker 中，校验并原子 staging；不得直接调用插件
  或修改游戏状态。
