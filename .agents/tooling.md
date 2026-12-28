# 构建、验证与工具规则

## 蓝源日报网站交互和上线（2026-12-28）

- 用户要求“整个的结构、动效等等之类的这些东西，翻页”。逐页检查首图、五条推荐、分类、列表翻页、月份、正文目录、前后篇、阅读宽度、主题、服区、资料和视频。特别验证手机展开菜单后每个选项实际可点，自动播放能恢复，不能只查控件尺寸。用三语、三服、低样本和高数据量，检查明暗色与系统减弱动态。主题修改注明来源并携带许可。分发 [975 圆体的子集](../services/kibo-daily/web/ART.md)，不依赖开发者机器的私人字库。
- 本地 `.temp/dec28/web/build.cmd` 不带参数完整编译，CSS 由 main.cpp 和 web/page.cpp 同时包含，改公共头后不能只编译页面。Docker 的实际 Linux 宏在 `.temp/dec28/site2/syntax.ps1` 核对。按顺序执行 `.temp/dec28/site2/views.cmd`、`.temp/dec28/site2/matrix.py`、`.temp/dec28/web/webtest-local.py` 和 `.temp/dec28/web/multi.py`。后两个只用隔离端口、临时 TLS PostgreSQL 和虚构数据，不能同时占用同一对端口。检查缓存、重复、公开门槛、跨日和正文统计一致性。运行目录下的 web/journal-v1.woff2 对应 Docker 构建复制的同名文件。
- 站点与 Windows 插件分开验证。部署现有 Railway 服务时保留项目、分支、根目录、卷、镜像类型、环境及地址，仅把源版本设到已核实的个人远端提交。查实际生效 SHA、健康页、按服聚合、图鉴、缩略图、字体和各页响应，线上只读。不得用测试上传验证正式库。

## 蓝源日报地图合并交付（2026-12-28）

- 特殊奇波标记只编入 SpecialKiboDaily，个人包与上游宿主测试共用同一 DLL。先在无活动宿主的安装目录执行 `pwsh -NoProfile -File tools/migrate_daily_identity.ps1 -CabbirdRoot .build/windows-vs2022/game-package/Cabbird -MarkersOnly -CheckOnly`，核对后去掉 `-CheckOnly`。只迁移旧标记专属设置，已有目标优先。核实目录、链接、ID 和内容后仅移出旧 SpecialKiboMarkers 包，保留 config、state 和手动禁用选择。
- 新装与回归使用 .temp/dec28/markers/ 下的隔离安装、run2.py、examine.py、settings.py 和 wire/。显式预建 package 根再复制各插件。核对丢帧或重复扫描、分地图汇总、旧包冲突、自动开关、自定义快捷键与下次加载，使用隔离数据，绝不向生产提交。旧 current_waves 依赖已不存在的个人快照，改用 wire/maps.cpp 的双地图虚构输入。
- 交付前检查全体在用插件的双宿主、JP/CN/global、i18n、Profile、声明和包内容。蓝源日报的出站 POST 都必须携带 deflate 头，压缩失败不能记为成功。

## 转向、战斗与后台负载验证（2026-12-28）

- 按同一输入比较转向时实体快照发布、技能密集时战斗快照、家园任务依赖读取和宿主绘制准备。2026-12-28 现场的 .temp/dec28/fps 夹具用 run.cmd 加用例名，覆盖 caps、quality、frames、sensors、ticks、carepost、workpost、fightpost、indexpost。walkpost 和 leases 直接链接生产库。所有夹具只在本机使用，改动依赖后重新编译。不要把独立工作段耗时相加当作整帧提升。最终宿主检查使用 walkfinal、warpfinal、embedfinal、leasevalid 和 corefinal.py，分别核对资源查找、两种 DX11 后端、并发撤销和核心 TLS。
- 联合压力测试在 .temp/dec28/fps 用 joint.cmd 编译 jointpre、jointpost，以相同新版 WARP 后端持续准备 2500 个纹理，另一线程每轮发布四次相机及 277 行实体快照，首帧追加一次命中并刷新战斗浮窗总览。仅计游戏线程这些工作，不计屏障等待。两边交错各 5 次，分别对每次的 99 分位耗时取中位数。离屏测试不能直接折算玩家帧率或整帧时间。
- 同轮 #372 的本地夹具 .temp/dec28/fps/pr372final.cmd 需要重新编译并运行。模拟两图共 8 个点位全未命中、单图 59 点无重复、3 秒恢复移动与 8 秒读目标、条件物种、纯孵化保留、切图不可用与中断、停止、许可与血量边界。界面用 .temp/dec28/dual/personal/ksaui.py 5 KiboSkillAuto 另测简繁两种目录。
- 组合构建使用 cmake --build --preset windows-relwithdebinfo --target cabbird_core_image FpsUnlock PerformanceTuning StatusBar HomeAutomation DamageStats ExplorationTools KiboSkillAuto。全新安装目录按下节验证。.temp/dec28/dual/personal/perf_ui.py 的首个参数是场景批次，后接五个界面插件名（不含 ExplorationTools 和 KiboSkillAuto 的后台改动），使用隔离的虚构数据检查简繁日文及四种窗口。核对核心导出、异常目录与 TLS，保留现有 cabbird.ini。插件可热更新，核心下次启动生效。
- 既有详细性能诊断开启时，可在运行日志核对 platform.game_tick_stall 的回调到达间隔和实际执行用时，以及 platform.ui_stall 的等待和持锁时间。同步查看性能调整的 update_gap 与长间隔分档。加载、切后台及回调跳过都会影响间隔，单凭间隔或状态条显示不能判断 GPU 帧率或卡顿原因。

## 同一插件包的双宿主验证（2026-12-28）

- 先检查所有内建插件及其共享代码的 API 前缀、可选字段和 Profile 路径，再对 GameRuntime 新安装目录的同一份包分别执行两边 RelWithDebInfo 下的 cabbird-plugin.exe validate。清单的未知属性在进入 DLL 之前就会失败。个人版支持的 conflicts 不写进共用清单，内建关系由 src/app/builtin_plugin_conflicts.hpp 在启用内建插件时提供。清单、DLL、资源逐文件与常用包比对。
- 本轮夹具在 .temp/dec28/dual，使用各自 SDK 与 UI 库编译 stock、personal 两个隔离宿主。run2.py 参数为宿主名，依次选 jp、cn、global。检查真实入口、加载、启动、每个已登记主窗口首帧、停止和卸载，再跑两边的 peer.exe 验证三种捕捉驱动切换。组合包分别放入旧包入口和只有清单的测试目录，对照拒载、放行。无游戏模块时的入口缺失用配对日服文件静态核对，jp-host.exe 复测。夹具不能接触个人配置、账号数据或提交统计。
- 游戏内行为由玩家验证。发给玩家的 ZIP 只取生产安装目录白名单，附安装说明、许可、署名和对应源码地址，不能打入配置、日志、存档或另一份宿主。上游 PR 只隔离源码提交范围，不能再给两种宿主分发不同的 ZIP。


- 2026-12-28 上游蓝源日报 #373 使用现有独立工作树 D:/AzurPro/Cabbird-upstream-daily，分支 pr/kibo-daily-community-20261227。后续获准更新同一 PR 时核实远端 head、最新 upstream/main 并保留现有审查历史。上游 SDK 仅通过 Profile.load 选区，离线用 .temp/dec28/matrix/build373.cmd，分别对 local373、legacy373 与 legacy142 运行解压包。独立抽卡构建选项 CABBIRD_BUILD_STANDALONE_GACHA_TRACKER 开启时核验两个目标，最后恢复 OFF 并核对 cmake_install.cmake，避免旧构建输出混入默认发行包。

- 2026-12-28 游戏外验证由 Agent 负责。离屏测试使用临时宿主的隔离状态目录，兼容旧版读写的插件还要隔离可写的插件包目录。测试前后对照构建包、安装预演和常用包，检查预设、测试导出、日志有无误入。TrialKibo 1.1.3 起 preset_1.cfg 至 preset_4.cfg 在宿主插件状态 out 下，安装目录仅用作旧预设读取来源。不得用测试文件覆盖玩家数据。
- 补充离线验证位于 .temp/dec28home/rest/safe145/，modal.py 对照 DamageStats 删除确认、取消、Esc 和打开命令及 StoryTools 奖励种类。历史文件生命周期仅使用该目录临时生成的独立战报。TrialKibo 请从当前源码重编 slot.cmd，不运行旧版会写插件目录的缓存夹具。文件对话框分支可模拟选择结果，单独注明系统窗口与游戏内行为的验收范围。

- 2026-12-28 蓝源日报 1.4.4 起必须先更新原 Railway 服务，再分发客户端。新协议允许当日随机 series，数据库复用现有唯一键和汇总正文，无需重建库或换卷。先在隔离 TLS PostgreSQL 用 .temp/dec28/web/deduprun.py 验证重复、并发、冲突、更正、结算、网页/API，再核对原项目 main 部署 SHA 和线上只读健康、统计查询。不得向生产站写测试数据。客户端 .temp/dec27/share-client/reinstall144.cpp、earlygrant144.cpp 覆盖整包删除后重装和先后授权，自动发送另有 60 秒间隔，手动操作与自动调度分别验证。

## 2026-12-28 日报与界面离线复核

1.4.3 起统一运行 cmake --preset windows-vs2022 和 cmake --build --preset windows-relwithdebinfo --target SpecialKiboDaily。只取 .build/windows-vs2022/package/SpecialKiboDaily，manifest 与 descriptor 同为 cabbird.special-kibo-daily。ZIP 唯一根目录 SpecialKiboDaily，仅交付 DLL、清单、三语、三份区域 Profile 和 gacha-names.json，逐文件对照常用包。沿用宿主 profile.client，旧服务无回调才用 LoadProfile 读取宿主匹配的区域数据，未知不猜测。在 .temp/dec28/matrix 用 build142.cmd 构建 local142.exe 和 legacy142.exe（v1.7.0 头），分别实载同一份解压 DLL。禁止并装或打包 state/config，独立测试不触发上游和 Release。旧个人安装先执行宿主外的身份迁移，下文此前的双 ID 路径仅用于定位历史数据。

用 .temp/dec28/migrate-test.ps1 测预检、冲突、重复、联接点和开关。用 .temp/dec27/share-client/combo.cmd 运行 recover143（误删、损坏、重启及日切）、lost_rewards143（误删后抽卡历史及记忆拆封去重）和 legacy143（模拟旧档、迟到回执和击败排除）。personal143 仅在用户要求核对本机现有日服记录时，以 PERSONAL_DAY 和 PERSONAL_INDEX 两个环境变量传入同一角色路径，只读核对。不得打印或提交个人路径、角色或记录。原件不在时不得用模拟记录冒充原件。三语缺档和击败入口用 .temp/dec28/draw-matrix/loss_ui.py 离屏复查。

在 .temp/dec28/tabs/ 用 suite.cmd 检查外观五合一实际 DLL，interact.py a d 做子窗口往返及伤害统计多场选人，lang.py 检查三语切换、自动识别和保存重载。伤害榜有异步绘制时必须让模拟 Worker 执行完成，空调度器不能证明能切语言。ki.py 与 preview.py 测放生筛选、批选、锁定和取消预览。弹窗连续操作必须保留窗口和弹窗状态。cards.py、route.py 只用离线图鉴卡片和路线快照。检查标题、控件值和请求队列，数值输入含步进键时还需核对焦点和最终保存值。关联夹具在对应 .cmd 中重建。所有脚本只在 .temp 使用。

用 .temp/dec27/share-client/combo.cmd 分别运行 nav_progress、nav_history、memory_resume、timeline、hatch28、real_batch、exclusion 和 burst28。progress28、history28 使用已替换的导航，旧 comboautoearly、login_hatches 的提前冻结预期及 memory_open 共用队列预期已退役。用 .temp/dec27/map-read/recheck.cmd 复核轮询真假死亡，用 combo.cmd replay28 和只读授权样本的环境变量 DAILY_SAMPLE 回放含不确定死亡的 Global 当日记录。不可将玩家文件复制进仓库。只允许隔离 HTTPS 替身。抽卡来源检验用 .temp/suite352/gacha_verified.cmd。三语离屏回放用 .temp/dec28/draw-matrix/daily.cmd 和该目录的 nav_run.py 及 death_ui.py，分服区生命周期用 .temp/dec28/matrix/ 下 local.exe、stock.exe 配自己的包。最新 UI 覆盖数据在 .temp/dec28home/rest/coverage.tsv。禁止真实抽卡、交易、真实上传或写玩家状态。常用包 GachaTracker 仅移除已核实的独立运行目录，保留私有记录。

附属透明窗口兼容模式的仓库默认值为 0。本机常用包 Cabbird/cabbird.ini 的 [Platform] SoftwareRendering=1 要保留。重建 cabbird_core_image 后核五个导出、异常目录、空 TLS 和文件哈希；核心下次启动生效，不能作为插件热换。日志 cabbird-platform.log 检查 attached=1 和 renderer=warp。离线使用 .temp/ui350/linked.cmd warphost 与 pages，不要求用户重现整机停机。

所有插件按热加载操作。构建后用 .temp/dec26-package.ps1 -Packages @("SpecialKiboDaily") 同步指定插件，追加 -VerifyOnly 复核。查常用包 plugins/.cache 对应会话实际加载文件、日志和角色日报读回。仅成功同步不能认定换代或实机验收。禁止通过修改角色档伪造插件结果。

## 2026-12-27 合并版与归档包核对

- 清单以 cmake/CabbirdBuiltinPlugins.cmake 登记的 PACKAGE_NAME 为准。旧的 66 包同装及“保留 AutoMill、Capture、PlayerCoords”仅为当时状态。归档列表与新要求见 .agents/integration-requirements.md 顶部。构建、清洁安装、常用包和本地发布预演分开验证，同时反查多余包。用户设置、缓存与存储不在清理范围。
- 构建树与预览由 cmake/RemoveRetiredPluginPackages.cmake 限定旧名、物理路径和插件 ID。不要把此脚本指向用户安装。常用包另核对安装内容，只清理已核实的十个旧插件目录及用户禁止的脚本控制台 LuaConsole。本次用户明确授权的常用包退役数据按本节下方限定处理。
- 组合插件回归只在 .temp/dec27 运行。kibo/test.cmd 检查规则与 ABI/UI，locate_test.py 检查定位，jp_contract.py 验配对 dump；layers.cmd 检查分层与配置，appearance_migration.py 检查五个配置域，five.exe 使用仓库当前构建的 AppearanceSuite DLL。新装验证不再依赖旧包。
- 新装先用 cmake --install .build/windows-vs2022 --config RelWithDebInfo --component GameRuntime --prefix .temp/dec27/<空目录>，Tools 同样安装。常用包用 & .temp/dec26-package.ps1 -Packages @('ALL') -VerifyOnly，另以 CMake PACKAGE_NAME 对照一级目录反查多余包。Windows 下退出游戏后运行 python -B tools/import_kibo_settings.py <Cabbird根目录>，可指定 --source-root，预检后加 --apply 只创建缺少的配置。Tools 同时保留 import_legacy_settings.py 和 import_dorm_settings.py。后者从 AppearanceSuite 1.3.2 起无需五个旧 DLL。此次退休清理仅此一次，不得在后续任务重复回收用户目录。
- 分支手动触发 `.github/workflows/windows.yml` 时从同次 GameRuntime 安装目录 `Cabbird/plugins/HomeAutomation` 校验并导出 `HomeAutomation-pr174`，包含 DLL、manifest、简繁目录、Profile 与 assets。不检出外部 PR 的可变代码，不使用第二构建树，不另设发布工作流。普通 push、PR、tag 不运行该独立导出。
- 满定弦离线复核用 `.temp/dec27/grade/test.cmd plan` 和 `.temp/dec27/grade/test.cmd combat`，分别覆盖日服整表与本地游戏接口夹具。`.temp/dec27/suite.cmd` 载入真实插件测试界面和生命周期，`python -B .temp/dec27/appearance_migration.py` 核对五个配置域。运行时从每个角色的活动表读取数据，脚本只用于离线验证。
- 启动器 MOD 的本地根目录为启动器同级 tools/AzurModManager/mods，菜单按需扫描。只导入文件夹、ZIP，启用写入 [mod]，导出到新建 Mods。检查本地原目录、同名保护、只读、键位来源及浏览器链接。检查目录接口可请求 GameBanana 的 apiv11/Mod/Index 与 Mod/<id>/ProfilePage，游戏编号 26516，勿把 GET 200 写成用户已下载、加载或实机通过。
- 完整排版核验先确认 AGENTS.md 玩家视角规则。离线夹具在 .temp/dec27/layout 内，使用当前 package/<名称>/plugin.dll 的 on_draw 与 HostUiServiceTable、宿主字体及 ImGui。先做组件/页面清单，再用模拟数据走真实控件。首轮矩阵 1280×720、1920×1080、2560×1440、3840×2160，对应窄窗、原始窗口、125% 和 150% 文字，并另测缩放组合。截图使用内存 WARP，不在用户进程或配置上操作。
- 2026-12-28 日报界面用 .temp/dec28/draw-matrix/nav_build.cmd 重编离屏宿主和真实入口，先更新夹具的三语目录，依次执行 nav_run.py zh-CN、zh-TW、ja-JP 后运行 nav_verify.py。其他在用 DLL 用 .temp/dec28/nav_plugins.py 检查尺寸，再运行 .temp/dec28/tabs/build.cmd 和 .temp/dec28/tabs28.py 以当前可见标签重建路径。必须核对所点页面实际选中，不能按预设名称、配置文件数量或零溢出推断全页通过。模拟入口和语言目录只在 .temp 中使用，实际游戏由用户验收。
- 排版验证要按实际依赖重建 cabbird_ported（包含 host_ui_service.cpp），连同 cabbird_ui 和插件重新链接离屏夹具。纹理用包内原始资源、DecodeUiImageRgba8、UiResourceRegistry 与 CreateStandaloneUiResourceRenderBackend，先 InvalidateDeviceResources / OnDeviceRebuilt，再核对 PrepareTexture 和 DrawTexture 的数量，只有资源请求成功不能算图标已画出。不同场景重置点击、输入焦点、滚动和弹窗，跨页操作用同一上下文。
- 启动器用 .temp/dec27/render.cmd 分别编译运行 modui、launchall、launchtiny、launchclick。为后三项分别设置 PASS 作为 layout/launcher<名称>/ 输出标识，检查 screen.tsv 的 bad、列表滚动和原始 PNG；点击夹具只记录回调，未创建真实启动器窗口。
- layout/rectprobe.cmd 直接链接宿主代理和窗口，核对旧表与新表。layout/hudclick.cmd 检查悬浮榜在弹窗打开时不响应、关闭后不误触和原位置恢复。重新构建 cabbird_ported、cabbird_plugin 或改动 UI 表后，重编 layout/runner.cmd、native.cmd 及纳入复测的原生夹具。
- 标签与滚动表用 layout/tabs.cmd 和 grid.cmd。窄屏应可按箭头逐项查看和下拉直达，扩大后恢复完整标签。核对宽表最右和最下两轴、首列固定、表头及实际末条，不能只按统计窗口的总宽度判断行内内容是否读得全。
- 离线录入与显示由 .temp/dec27/layout/runner.cmd 构建 scene.exe，场景 actions 使用 key 与 mods 传递快照和边沿；saved.json 是测试宿主停止后的输出，必须回传同一 DLL 复查。新建按键界面复用 windows_key_name.hpp、plugin_support/hotkey_label.hpp 和 hotkey_prompt.hpp，宿主/启动器用 host_key_name.hpp。测试不能只看 ID 或 F 键，逐项断言显示名、框内可见性、绑定保存与重载。
- 玩家验证要实点开关、重置、取消与 Esc，核对操作后的请求、目标与原值。打开弹窗的 open_popup 与 begin_popup_modal 保持同一 ID 作用域，跨标签页时把打开请求转交外层。涉及查找需覆盖长名称被选中后的页面和无匹配、清空搜索后的已选项。
- SpecialKiboDaily 的 CMake 缓存变量 CABBIRD_KIBO_STATS_ORIGIN 仅允许空或公开 HTTPS 主机地址，无端口、路径和凭据。正常未配置版本传 -DCABBIRD_KIBO_STATS_ORIGIN= 保持空值，不产生未经同意的共享。独立服务不进 Windows 包；数据库只在私有环境变量配置。
- 日报容量离线验证在 .temp/dec27/share-server，独立 127.0.0.1 PostgreSQL 17.12 TLS 测试库，服务 HTTP_WORKERS=8、TRUST_PROXY_HOPS=1（本机模拟）。新库 REPORT_LIMIT=200000、PAYLOAD_LIMIT_MIB=1024 执行 python -B volume.py 100000 100，再用 350000/1536 重启相同测试库执行 python -B volume.py 300000 100 100000。不得指向任何真实库。每份 100 行（50 推定捕捉、25 推定孵化、25 观察），旧口径基线，后续扩大来源与新增词条后再单独跑。
- 网页原生 C++ 布局验证 .temp/dec27/webcheck/check.cmd，MSVC /W4 /WX，输出 samples/*.html 的虚构样例。离线浏览器仅站内 localhost 测试地址和该样例，不启动游戏或桌面。小屋独立 .temp/dec27/house-ext/test.cmd 分别带 reader、filters 和 receipt 参数，JP 合同 python -B .temp/dec27/house-ext/jp.py。
- 家园长列表的离屏验证见 .temp/dec27/house-ext/，HomeAutomation.exe HomeAutomation <结果根> zh-CN <场景.json>。verify-home.py home-final-s home-final-n home-final-base home-final-scaled home-final-tw 之外补 home-final-small。网页运行 .temp/dec27/webcheck/check.cmd 后用同目录 matrix.py，controls2.py 依赖 v2 本机模拟站。截图须标明模拟。
- 日报最新回归用 .temp/dec27/map-read/test.cmd 和该目录 verify_jp.py，.temp/dec27/share-client/test.cmd tests、strict.cmd、wire_test.cmd，以及 .temp/dec27/webcheck/controls3.py。地图多源测试使用生产头文件和 C ABI 的离线数据，禁止接游戏。网页最新测试需正式 v2 页面配 55743 模拟库，端口只绑回环。
- 改 host_ui_service.cpp 或 plugin_manager.cpp，先在 .build/windows-vs2022 的 *.vcxproj 定位实际 target。两者均属 cabbird_ported（不是 cabbird_ui 或 cabbird_plugin）。重建后重新链接离屏 runner、seed 和受影响 DLL，避免静态链接旧实现。
- 离线本地验证可从 .temp/dec27/map-read/history.cmd 检查个人历史范围和选择，从 .temp/dec27/webcheck/check.cmd 生成虚构页面，matrixField.py 检查圆环和布局。已在本机起专用模拟库和网页时才运行 controls15.py、net14.py 标识、summary15.py，分开执行以尊重请求额度。测试不发公网，预览结束只停止对应 demo。
- 日报 HTTPS 默认站点 https://kibo-daily-production.up.railway.app，曾缓存空地址的本机构建需显式传 '-DCABBIRD_KIBO_STATS_ORIGIN=https://kibo-daily-production.up.railway.app'；离线用 '-DCABBIRD_KIBO_STATS_ORIGIN='。上游及本机都不得在未确认时上传；测试数据只进离线夹具。新加坡 kibo-daily 容器服务 HTTP 10000 单卷 /var/lib/kibo，部署需保留原卷和 HTTPS 校验，HOME=/run/kibo。服务费用、额度、备份迁移与环境变量见 services/kibo-daily/CAPACITY.md。
- 同一 Railway 服务为独立镜像 KIBO_SERVICE_IMAGE=standalone，保留现有持久卷，代码经固定远端 SHA 部署。临时演示按 services/kibo-daily/README.md 执行，仅送 /v2/daily?demo=1，先验证 API 中 demo 标志，普通查询不得有该标志。清理时仅限已标记的 kibo_demo，禁止覆盖正式数据或删除卷。
- v1.7.1、v1.7.2 个人整包使用的 local.special-kibo-daily 仅是迁移来源。对已有个人安装，在宿主停止时，先从仓库根执行 pwsh -NoProfile -File tools/migrate_daily_identity.ps1 -CabbirdRoot "实际的 Cabbird 目录" -CheckOnly。确认后去掉 -CheckOnly 执行，复查 NewFiles 为 0、CopyEnablement 为 False。只复制该 ID 的分服区日报、历史、分段、抽卡缓存和 config-filter.json，保留旧件与显式启停设置。遇到冲突或目录联接停止，不覆盖或合并两份历史。对 cabbird.special-kibo-daily 的原独立版不运行迁移工具。
- 先核对本地 main 与 origin/main、upstream/main 以及所有分支和 PR 头。个人版本仅提交并普通推送 main。另允许按用户要求备份，或以 git worktree add --no-track -b pr/<插件名> <独立目录> upstream/main 创建上游插件适配分支。只适配插件和必要依赖，按上游预设构建，检查 git diff --stat upstream/main...HEAD 与 git merge-tree --write-tree upstream/main HEAD，普通推至 origin 对应分支后向上游 main 提 PR，复核 GitHub mergeable。发布用未占用的新 tag 指向已推送的 main；本轮按用户要求触发即止，不等待远程结果。
- 本次用户追加授权清理退役插件的专属设置和状态。核实常用包绝对物理路径、无链接、对应 ID 与内容、组合版设置及无活动游戏缓存后移至回收站。仅移除对应启用键，保留全部在用配置、缓存、日志及第三方文件，不把本次授权延伸到其他安装。

## 2026-12-26 当前核验

当前 PowerShell 继续使用已核实的 CMAKE_COMMAND:INTERNAL 和 windows-relwithdebinfo 预设。
- 2026-12-26 17:36 UTC 复核 `DamageStats` 伤害回放无效果。日志确认插件加载且 `live=true`，但没有采样记录。根因是可选的 `cabbird.unity.entities` 与 `cabbird.unity.il2cpp` 只在 `Load` 查询一次，服务晚于插件发布时会永久空指针。修复后执行 `cmake --build --preset windows-relwithdebinfo --target DamageStats --parallel 4`，再运行 `.temp/dec26-package.ps1 -Packages ([string[]]@('DamageStats'))`，结果为 1 个 descriptor、0 mismatches、11 个运行文件、`SHA-256 mismatches=0`。i18n 与 Profile 检查均通过。日志没有继续产生新会话，未执行或证明游戏内热重载与实际战斗回放。
- 2026-12-26 17:40 UTC 上游新增四提交已用普通 `git merge --no-edit upstream/main` 收口，冲突文件逐一保留当前本地适配版本，merge commit `7e9d5ce` 已创建。合并后必须重新构建受影响的 AutoGift、HomeAutomation、KiboEggScanner、WorkKibo，并再次运行 i18n、Profile、descriptor 和常用包同步，不能沿用合并前的产物证明。
- 2026-12-26 17:47 UTC 已完成整包 `windows-relwithdebinfo` 构建和 `GameRuntime` 安装，`cmake --build` 与 `cmake --install` 均返回 0。随后 `.temp/dec26-package.ps1 -Packages @('ALL')` 返回 `ABI descriptors 66 mismatches 0`、`packages=66 files=1274 copied=0 SHA-256 mismatches=0`。最后手动触发 GitHub Actions `windows` workflow `51984526685`，远程 `build` job 成功。该次 workflow_dispatch 没有 release tag，因此只生成构建资产，不代表创建了 GitHub Release。
- 2026-12-26 17:54 UTC 只读审查 `cabbird-runtime.jsonl` 的最近会话时，按 `session_id`、`plugin.manager` 启动记录、`plugin_id` 错误和业务消息统计加载与长期未触发插件。日志只到 16:55:36 UTC，所有结论都标明为旧会话证据。发布前必须取得新构建运行日志，区分启动时序、能力缺失和用户没有触发操作，不能仅凭“没有日志”判定插件有问题或通过。
- 远端 Release 已为 `v1.7.0`。标签指向 `cede772dc4118e6c01a7b00167a3c3187bd39b29`，GitHub Actions `windows` workflow `51986444173` 的 build 与 release job 均成功，运行包、SDK 和 Tools 资产已发布。Node.js 24 强制兼容提示是 workflow 依赖告警，不是构建失败。
- 2026-12-26 运行中问题复核使用 `.build/windows-vs2022/game-package/Cabbird/logs/cabbird-runtime.jsonl`，当前会话为 `local-42940-17982847543083708-1`。`CombatTools` 的 KiboDuelAPI 早期缺失已按惰性日服类型处理为 2 秒退避重试，使用 `cmake --build --preset windows-relwithdebinfo --target CombatTools --parallel 4`，随后执行 `.temp/dec26-package.ps1 -Packages ([string[]]@('CombatTools','HomeKiboPlanner'))`，结果为 2 个 descriptor、0 mismatches、11 个运行文件、SHA-256 `missing=0 different=0`。该同步不覆盖用户配置。
- 当前日志中 `HomeAutomation` 的分时字段和 `SpecialKiboMarkers` 的全图定位开始/完成区间仅作性能证据。用户本轮要求先修功能，暂不因这些记录改动卡顿路径。后续若重新定位卡顿，优先使用同一会话的 `platform.game_tick_stall` 记录和 `slowest_update`，区分宿主帧未到达与插件回调耗时。
#349 合并前在现有主构建树重建 AutoGift，.temp/dec26-gift.cmd 重新编译后执行 22 项离线检查。增量校验使用 .temp/dec26-package.ps1 -Packages AutoGift，从 CMake 的 PACKAGE_NAME 取白名单，对主构建包先 validate 和入口握手，再仅复制变化的运行文件，复核 SHA-256 和常用包入口。4 文件中复制 2 个，DLL 5BAB823AAAE5107310C68D693FE6BBAEA47241C128D29C38F6B6588EBE986CAC。此脚本不替代新安装目录清单对照，不触及旧额外包或用户设置。
- 本轮 KiboRelease 用 .temp/kibo-348/test.cmd、locate_test.py、jp_contract.py。地图两项用 .temp/map352_tests.cmd、.temp/map352_jp.py。技能图鉴用 .temp/ksa353/suite.cmd（完整链带 BIND_PETS）、behavior.cmd、jp.cmd。主构建树重建四项，检查及同步用 & .temp/dec26-package.ps1 -Packages @('KiboRelease','KiboSkillAuto','SpecialKiboMarkers','PlayerTeleport')，当轮 DLL SHA-256 前缀依次 28E362654AD1、D9A1629C7A58、61739E6EFD7D、BD5C6ADF544D。
- .temp/dec26-run.py 在原工作区以独立 MSVC 临时可执行文件编译离线样例，不注册生产 target。dec26-butter、dec26-global、dec26-map-render、dec26-map-receipt 和原 mapmarkers_latest_contract、mapmarkers_birthpoint_contract、mapmarkers_egg_poll、mapmarkers_eggs_reset 通过。ButterflyBatExtermination、GlobalExtermination、MapMarkers 的 DLL SHA-256 前缀为 1918D10B8E1C、DFE2760A588F、2458D79039CC。
- 宿主离线回归 `.temp/ui350/linked.cmd` 使用本次 windows-relwithdebinfo 的实际库，运行前先构建 cabbird_ported、cabbird_core_image，改 UI 或宿主库后重新链接。`.temp/ui350/pages.cpp` 使用内存 ImGui，无系统窗口或真实输入。测试用本地仓库缓存和临时配置，无外部下载。
- 临时离线 PluginManager 验收在 `.temp/dec26-offline-host` 独立 GameRuntime，配套 `.temp/ui350/linked.cmd catalog26` 与 `activate26`。后者使用 JP 选区、无游戏的服务表、内存 ImGui、隔离配置、测试内清理回调及不接收设备输入的队列，不更新游戏，不发送请求。读取 `.temp/dec26-run/startup26-jp.jsonl` 逐条核对 state、render、faults、reloaded、stopped，不能仅看退出码。后台静音不启动真实音频，FreeFlight 的进入字节在 `.temp/dec26-profile-check.py` 静态核对。
- 宿主滑块检查使用 .temp/ui350/linked.cmd sliders26，真实 HostUiServiceTable、ImGui 独立帧和测试内存中的输入队列。运行前重建 cabbird_ported 和 cabbird_core_image，重新链接夹具以免沿用旧静态库。该测试不发送桌面输入。
- Tools 安装时保留 tools/import_legacy_settings.py 与 import_dorm_settings.py 同目录。关闭宿主后在解压工具包根目录先运行 `python -B tools/import_legacy_settings.py <Cabbird目录>`，可加 `--source-root <旧Cabbird目录>`、`--plugin AutoMill` 或 `--plugin Capture`。预览确认后加 `--apply` 才创建缺失项。保留原文件，跳过目标冲突、石磨续跑或已存在的旧 RouteCapture 配置。Capture 仅接受已核验的 RouteCapture 0.4.9，新版本需先验证读取语义。此次安装到 .temp/dec26-tools-legacy 后两脚本与源码字节一致，.temp/suite352/legacy/test-pack26.py 以包内模块和 CLI 做临时树与 C++ 反序列化往返，135 项通过。
- 以最终提交的 v1.6.18 配置完成 windows-relwithdebinfo 后，用 `.temp/dec26-package.ps1 -Packages ALL -VerifyOnly` 复查插件。主体从独立 GameRuntime 安装目录核对，保留用户仓库和个人数据。离线宿主验证使用 .temp/ui350/linked.cmd 分别构建 catalog26 与 activate26，输入独立安装目录，配置与记录写到测试目录，再核实 .temp/dec26-run/startup26-jp.jsonl 的 ID、故障、帧、重载及停止状态。不要对常用包运行该隔离夹具。
- 本地有用户自留未跟踪文件，故仅在本地预演时使用 `tools/package_release.ps1 -BuildDirectory .build/windows-vs2022 -Version 1.6.18 -Configuration RelWithDebInfo -OutputDirectory .temp/dec26-package-c6a -AllowDirtySource`。执行前核对跟踪内容与 c6a57f05 相同。四份预演 ZIP 逐项对照安装文件并检查完整性，运行包 1303、SDK 62、工具 13、符号 78，含 70 PDB。预演包不上传，远端工作流从标签干净检出独立构建。
- 发布后用 gh run download 读取标签工作流的 release-archives，并以 gh attestation verify 限定仓库、windows.yml、标签和源码提交。另用 gh release download 从正式发布独立下载，核对 GitHub 元数据、各文件 SHA-256 和归档字节。SDK 导出的 CabbirdSDKTargets.cmake 含 cmake/CabbirdTargets.cmake 在每次构建独立生成的编译定义，比较本地和远端 SDK 时仅该值与换行存在差异。远端 SDK 的 share/cabbird/examples 用独立 VS2022 消费者配置并指定该 SDK 的 CMAKE_PREFIX_PATH，四个示例均编译、校验且描述符一致。

## 2026-12-23 上游四插件续接

- 本次上游 `ea110b28` 真实 merge 到 HEAD `93add9e` 后，`HomeAutomation` 和 `GlobalExtermination` 使用标准 RelWithDebInfo target 构建成功，`AutoShop` 和 `ChiyoTeamAuto` 也已重建。
- 当前 PowerShell 不提供 PATH 中的 `cmake`。按既有规则从 `.build/windows-vs2022/CMakeCache.txt` 读取并验证 `CMAKE_COMMAND:INTERNAL`，使用 `D:/Microsoft Visual Studio/2022/Professional/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe` 完成构建和 GameRuntime 安装。
- 本轮标准包同步后，四个受影响插件的源包和 `game-package/Cabbird/plugins` 运行文件递归 SHA-256 均一致，文件数为 847、7、4、16。`.pdb/.lib/.exp` 仍不复制到运行包。
- `.temp/current-plugin-descriptor.exe` 对 `HomeAutomation`、`GlobalExtermination`、`AutoShop`、`ChiyoTeamAuto` 的本构建包入口握手返回 0 mismatches。该夹具不执行 on_load/on_start，也不代表游戏内行为通过。
- 复核时若 DLL 已重建，必须连同 manifest 与 locales 一起重新比较。此次发现并修复了 `ChiyoTeamAuto` 常用包残留旧 descriptor 资源的问题，当前四插件合计 874 个运行文件（847+7+4+16）均与构建包 SHA-256 一致。
- 全包递归复查发现 `PerformanceTuning/locales/zh-TW.json` 仅有换行格式差异但 SHA-256 不同，已从当前构建包重新覆盖。该阶段的旧结果为 1273 个运行文件一致，最终 ChiyoTeamAuto 重建后的计数以本节末尾复核为准。
- 2026-12-23 续审又重建 `HomeAutomation`、`AutoShop`、`ChiyoTeamAuto`、`GlobalExtermination`、`SpecialKiboDaily`、`CaptureNotify`、`AppearanceSuite`，七个 target 均成功。`.temp/current-plugin-descriptor.exe` 对源包和 `game-package/Cabbird/plugins` 均返回 `ABI descriptors 7 mismatches 0`。
- AutoShop manifest 曾与入口 descriptor 的作者集合不一致，现已恢复为 `Cabbird / Compeador / Stars426 / CarolBicsi` 并重建。常用包中的旧 `DamageStats/DamageStats` 生成副本已用 CMake `-E remove_directory` 清理。`PerformanceTuning/locales/zh-TW.json` 已用 `cmake -E copy_if_different` 从主构建包同步，哈希一致。
- 锁释放后的最终只读复核确认主构建包 67/67 个插件目录均有 `plugin.dll`，排除 `.pdb/.lib/.exp/.ilk/.obj` 后的 1,272 个源包运行文件与常用包同路径 SHA-256 全部一致，缺失 0、差异 0。常用包额外保留 `.cache` 978 个文件和 `TrialKibo/out` 8 个本机状态文件。64 个当前内建插件两边均为 `ABI descriptors 64 mismatches 0`。
- 本次包核对排除 `.pdb/.lib/.exp`，递归比较源包与常用包的运行 DLL、manifest、locales、assets、profile。不要把入口握手、包哈希或离线夹具结果写成游戏内功能完成。

## 既有 JP 崩溃的离线诊断

2026-12-23 实查游戏日志位于 E:/YostarGames/AZUPRO_JP/PersistentDataPath/Log/，常用包日志位于 .build/windows-vs2022/game-package/Cabbird/logs/。Unity 已有 crash.dmp/Player.log 位于 C:/Users/CarolBicsi/AppData/Local/Temp/YostarJP/AzurPromiliaJP/Crashes/，WER 已有转储位于 C:/Users/CarolBicsi/AppData/Local/CrashDumps/。可用 D:/Windows Kits/10/Debuggers/x64/cdb.exe 仅读取这些文件，不需连接或操作游戏。按日志中的实际插件映射基址计算故障返回 RVA，再用对应本次构建的 DLL/PDB 解析；新旧会话 runtime=1.6.10 相同，不能用该宿主版本串代替插件版本。

用户回退旧整包作为对照后，单插件修复只同步本主构建树 package/<插件>/ 内的运行文件及资源到对应常用 plugins/<插件>/，排除 .pdb/.lib/.exp 并逐个核对 SHA256，不覆盖配置，不连带恢复其他未验证插件。这种增量交付不能继续沿用此前全量包文件数一致的结论。2026-12-23 最新增量涉及七个插件，共复制 23 个运行文件，902 个运行文件 SHA-256 全部一致，源包和常用包各 7/7 DLL 入口握手通过。通用离线夹具为 `.temp/current-plugin-descriptor.exe <包根目录> <插件目录名...>`，只加载本次构建或已校验同步的 DLL，不执行 on_load/on_start。

SpecialKiboDaily 已登记生产 target。可用 `cmake --build --preset windows-relwithdebinfo --target SpecialKiboDaily` 重建。专项离线入口为 `.temp/build_special_kibo_persistence.cmd`，覆盖宿主存储、加载迁移、日切及明细往返。AppearanceSuite 的更新夹具为 `.temp/appearance_model_update.cmd`，基线和五合一用独立夹具可执行文件。此次 SpecialKiboDaily、CaptureNotify 和 AppearanceSuite 的常用包增量复制 6 个文件、核对 30 个运行文件，两个包根分别通过 3/3 DLL 入口握手。

SpecialKiboDaily 保存测试还覆盖后台从共享记录快照序列化、失败保留 dirty 状态与历史记录，以及仓库详情重新出现、保存并重启读取。该夹具只运行本机离线对象和宿主存储替身，不覆盖游戏回调真实时序或登录切号行为。

## 标准构建

Windows x64、Visual Studio 2022 C++ 工具链、Windows SDK、CMake 3.22+。
共享主构建树固定为 `.build/windows-vs2022`，不得新增竞争性的主构建树或修改生成文件掩盖源码问题。

```powershell
cmake --preset windows-vs2022
cmake --build --preset windows-relwithdebinfo
cmake --install .build/windows-vs2022 --config RelWithDebInfo `
  --prefix .build/windows-vs2022/game-package --component GameRuntime
```

`build.cmd` 包装同一序列。本项目的 MSBuild 调用不额外传 `--parallel`。
PowerShell 找不到 `cmake` 时，读取现有 `.build/windows-vs2022/CMakeCache.txt` 的 `CMAKE_COMMAND:INTERNAL` 并验证该可执行文件存在，用其绝对路径执行相同命令，不另建构建树。整包安装后，逐插件比较 `package/<插件名>/` 与 `game-package/Cabbird/plugins/<插件名>/` 的运行文件和包资源，可直接逐字节比较；`.pdb/.lib/.exp` 属于开发产物，不要求出现在运行包中。保留常用目录的用户配置、数据与宿主 `.cache`，不能把其额外文件当成待删除的包差异。

- PowerShell 中带点的 CMake 版本参数整段引用，例如 `'-DCABBIRD_RELEASE_VERSION=v1.6.10'`。普通分支构建及手动测试不发布；Release 仅由推送新的 `v*` 标签触发，必须先核对远端目标头与标签可用性。不要把标签成功推送写成构建或发布已成功。
- 用文件写入命令全名和 `-LiteralPath`，不要用短别名猜含义，特别是 `scb` 是设置剪贴板而不是写文件。
`build.cmd fixtures` 开启已有的独立平台预览；`build.cmd package` 额外暂存 Tools、SDK。
默认构建与 CI 不加入本机 fixture / test / smoke。新增验证源码和脚本全部放 `.temp/`，禁止提交。

## 验证范围

先构建直接受影响的 target，再运行对应的独立验证。修改共享边界、构建图、ABI 或发布包时，
沿依赖关系扩大范围；不能因某个目录名称默认跑全套验证。
验证从公开合同和独立观察的行为出发，不复制实现算法，不为测试开放生产 API。
不为简单可逆改动堆叠测试。结果在回复中说明，不新增审计文件、回滚副本和测试体系。

公开 SDK 改动要验证已安装 SDK 的外部消费者；Core 变动需要确认手工映射要求的导出、异常桥与空 TLS 目录。
`abi/cabbird-sdk-v1-windows-x64.json` 是既有布局基线，不能为了验证通过随意改写。
环境不允许的验证必须明确说明限制，构建成功不代表游戏地址和游戏行为已经实测。

插件 manifest 与 DLL 入口的身份/版本需要分别核对。需要离线握手验证时，仅在独立自有进程加载本构建树产出的 DLL，按公开 SDK 和宿主实际合同检查入口、descriptor 的大小/API/身份/版本及必要回调，不调用插件 on_load/on_start 或连接游戏；这与包校验、插件功能测试是不同层级。夹具放在 .temp/，不注册到生产构建或 CI，也不加载来源不明的旧 DLL。

Windows 本机的 Python 命令可能由 pyenv 的 python.bat shim 提供；在 .cmd 夹具中调用时使用 call python 或 Python 可执行文件的绝对路径，避免批处理提前退出却返回 0。核对编译和测试本身的输出与退出码，不能把仅生成夹具源码的输出当作测试通过

## 工具边界

| 工具 | 用途与边界 |
| --- | --- |
| `cabbird-platform-preview` | 独立窗口运行完整管理界面，不附加游戏；先 `build.cmd fixtures` |
| `cabbird-cli` | 通过命名管道诊断；修改其他进程的命令仅用于用户明确授权的自有测试目标 |
| `cabbird-plugin` | 离线校验、打包和生成 bundle；输入输出目录树分离，不加载插件或连接游戏 |
| `cabbird_inject` | 开发注入工具；不能作为日常验证，不结束或重启目标进程 |
| `tools/check_plugin_i18n.ps1` | 只读校验插件目录、key、占位符、英文回退与服务声明 |
| `tools/package_release.ps1` | 标准构建后按明确版本、目录暂存并打包发布组件 |

实时 Profile 重扫、实体扫描、游戏进程读写都需要明确请求与正确 PID / Profile 上下文。
日志、dump、Profile 与诊断包可能包含敏感路径和数据，分享前审查。后台 tracker 必须停止。

## Git

用户要求 Codex 更改摘要只列需要处理的改动。本机通过 Git 的 info/exclude 排除 /.ignore、/damage_replay_runtime_contract.obj、/scan_key.obj、/docs/superpowers/、/graft/、/plugins/MapMarkers/plugin.dll。原件保留，仍可直接读取，不上传这些内容。不全局屏蔽未跟踪文件或所有 DLL，不对已跟踪源码使用 assume-unchanged、skip-worktree。若状态显示修改而内容无差异，先逐字节比对磁盘、索引与 HEAD，再刷新文件状态并验证索引对象未变。用 git status --porcelain=v1 --untracked-files=all 检查摘要计数，真实改动保留可见。

保留初始工作区改动，使用 `git status --short --branch`、`git diff --check`、`git diff --staged`。
只有用户或明确任务流程要求时提交，使用 Conventional Commit；仅暂存明确路径，禁止 `git add -A`，
禁止提交 `.local/`、`.temp/`、`.build/`、日志、dump 或其他任务的文件。

整合上游后，发布前必须执行 `git fetch upstream main` 与 `git fetch origin main`，随后运行
`git merge-base --is-ancestor upstream/main origin/main`（退出码须为 0）和
`git rev-list --left-right --count upstream/main...origin/main`（第一列须为 0）。仅 `git push`
成功无法证明上游已合入；失败时继续处理合并，不创建本次整合的 Release tag。UI ABI 有差异时，
保留上游公开前缀、本地扩展追加在后，宿主与所有插件需一并重建及安装，常用包不得混用旧布局的产物。

### 外观显示偏好离线导入

一次标准构建、一次 GameRuntime 安装，常用包和发布包均同时包含五个原版和独立的 `AppearanceSuite`。不移动原插件、不另建对照包、不使用构建二选一开关。六个入口、六个 ID，保持独立启用状态；五合一声明和原五个 ID 互斥。新版本 `KiboSkillAuto` 默认注册。

关闭游戏和启动器后运行 `python -B tools/import_dorm_settings.py .build/windows-vs2022/game-package/Cabbird` 预检，添加 `--apply` 才导入。按 ID 检查合成包 `carolbicsi.appearance-suite`、1.3.0 或 1.3.1、有效入口及五项互斥声明，不根据文件夹名猜版本。原地导入检查五个原版配置域，文件名不变，写入五合一自己的配置目录；需要读取另一安装的设置时另加 `--source-root <原安装下的Cabbird目录>`。原文件保留、不覆盖已有目标，不迁移账号记录，也不代为启用或停用插件。脚本随 Tools 组件发布。

验收包数量按全新临时目录安装的 GameRuntime/plugins 实际目录清点，再逐个执行包校验和描述符握手；不把关闭的可选目标或构建目录中遗留 DLL 计入。入口文件存在性检查不能代替握手。

### 2026-12-23 本轮收尾更新

- HomeAutomation 照护面板接线已进入 plugin.cpp，目标构建成功，全量 i18n 检查通过，Profile 检查通过。
- 本次 HomeAutomation 847 个运行文件和资源已同步到常用包并逐项 SHA256 一致。游戏内照护操作、设置重启往返和播种仍未验证。
- upstream/main 是 HEAD 祖先，当前计数 0 / 268。未提交、推送或发布。
- 全插件功能核验和开放 PR #305/#317/#320/#328 逐项核验仍未完成。#328 仅只读审查，.temp/pr320-audit-result.txt 当前不存在。慢帧没有新日志证据，奖励崩溃修复仍待用户实机确认。

## 2026-12-23 当前有效状态覆盖

以下内容优先于本文件中的旧快照。

- HEAD 93add9e 已真实合并 upstream/main ea110b28，祖先检查通过，upstream/main...HEAD 为 0 / 268。新增上游提交为 #306、#305、#331、#326。
- HomeAutomation 1.6.20 奖励 Hook 已修复为对象指针，离线 ABI/回调合同通过。照护面板已接入 plugin.cpp，HomeAutomation target、i18n、Profile 检查通过，847 个运行文件已同步常用包并逐项 SHA256 一致。
- 游戏内验证由用户自行完成。本项目不把游戏启动、照护、播种、设置重载、交易、卡顿或闪退的现场结果写成已验证。用户反馈后再按日志和转储修源码。
- 全插件功能完整性和开放 PR #305/#317/#320/#328 仍是源码审查任务。#328 只读审查，尚未移植。
- 工作树中的既有修改、删除和未跟踪文件必须保留。当前未提交、未推送、未发布。

### 2026-12-23 18:01 UTC 当前构建与同步记录

- 重新抓取上游后，`upstream/main...HEAD` 为 `0 / 268`，`origin/main...HEAD` 为 `0 / 11`。没有执行推送或发布。
- 增量重建 target：`ChiyoTeamAuto`、`GlobalExtermination`、`HomeAutomation`、`SpecialKiboDaily`、`CaptureNotify`，构建退出码为 0。
- 从 `.build/windows-vs2022/package/<插件>` 同步这五个插件到 `.build/windows-vs2022/game-package/Cabbird/plugins/<插件>`，共复制 877 个运行文件。入口夹具对源包和常用包分别报告 `ABI descriptors 5 mismatches 0`，文件哈希核对 `missing=0 different=0`。
- 同步脚本只复制 DLL、manifest、locales、assets、profile 等源包运行文件，排除 `.pdb/.lib/.exp/.obj/.ilk`，不覆盖用户配置、缓存或旧额外插件目录。
- 本轮门禁：`tools/check_plugin_i18n.ps1`、`tools/check_plugin_profiles.ps1`、`git diff --check` 均为 0。GameRuntime 全量安装仍因缺少 `RelWithDebInfo/CabbirdLauncher.exe` 在宿主阶段失败，不能报告整包安装成功。

## 2026-12-23 常用包同步复核（当前执行）

- 使用 VS2022 CMake 绝对路径执行 `cmake --build --preset windows-relwithdebinfo --target ChiyoTeamAuto --clean-first`，成功生成当前 `ChiyoTeamAuto` DLL。源码、构建包和常用包的 manifest/descriptor 版本均为 `0.2.0`，两份入口核对均为 `ABI descriptors 1 mismatches 0`，15 个运行文件 SHA-256 一致。
- 随后执行 `cmake --install .build/windows-vs2022 --config RelWithDebInfo --component GameRuntime`，64 个当前内建插件的 DLL 和包资源已落到 `game-package/Cabbird/plugins`。source package 的 1,272 个运行文件逐项与常用包一致，64 个当前内建插件两边入口核对均为 `ABI descriptors 64 mismatches 0`。
- 安装命令在最后安装宿主时因当前构建树缺少 `RelWithDebInfo/CabbirdLauncher.exe` 返回失败。插件同步部分已完成，不能把整条 GameRuntime 安装命令记为成功。旧 `game-package/Cabbird/Cabbird/plugins` 层是历史残留，不作为当前运行根。`TrialKibo/out/` 的 8 个本机生成文本保留，未覆盖用户数据。
- 本次重跑的全量 i18n、Profile 和 `git diff --check` 均退出码 0。i18n 的“未使用 key”与 GlobalExtermination 长描述提示仍是非失败警告。以上仍不代表游戏内功能、卡死或闪退已验证。

## 2026-12-23 最终包状态（以本节为准）

- 已补建前一轮 source package 缺失的 14 个内建 DLL，并再次构建 `ChiyoTeamAuto`。当前 67 个 source package 目录均含 `plugin.dll`。
- 64 个当前内建插件在构建包和常用包入口握手均为 `ABI descriptors 64 mismatches 0`。1,272 个运行文件递归 SHA-256 均一致，缺失 0、差异 0。常用包额外保留 `.cache`、AutoMill、Capture、PlayerCoords 等本机状态或旧插件。
- 旧 Capture 的 manifest/DLL 署名不一致（Azur/Sakuya），不计入当前内建握手。构建、入口和哈希结果不代表游戏内功能或稳定性。

## 2026-12-23 最终当前状态

- 本轮补建了 source package 缺失的 14 个内建 DLL，并再次构建 `ChiyoTeamAuto`。当前 `.build/windows-vs2022/package` 的 67 个目录均有 `plugin.dll`。
- 当前内建插件共 64 个，构建包与常用包的入口握手各为 `ABI descriptors 64 mismatches 0`。递归运行文件共 1,272 个，SHA-256 缺失 0、差异 0。常用包额外保留 `.cache`、AutoMill、Capture 和 PlayerCoords 等本机状态或旧插件。
- 旧 Capture 的 manifest/DLL 署名不一致（Azur/Sakuya），不计入当前内建握手。构建、入口和哈希结果不代表游戏内行为或稳定性。

## 2026-12-23 收尾终态（当前有效）

- 最终门禁实际退出码均为 0：`tools/check_plugin_i18n.ps1`、`tools/check_plugin_profiles.ps1`、`git diff --check`。
- `.build/windows-vs2022/package` 共 67 个插件目录，67 个均含 `plugin.dll`。当前内建清单 64 个，source/common descriptor 复核为 `64/64、0 mismatches`。
- source package 与 `game-package/Cabbird/plugins` 的 1,272 个共有运行文件 SHA-256 全部一致，缺失 0、差异 0。锁释放后的复核当时统计常用包本机额外状态为 `.cache` 978 个文件和 `TrialKibo/out` 8 个文本，均保留。`.cache` 数量会随宿主运行变化。旧 AutoMill、Capture、PlayerCoords 也保留，旧 Capture 的作者不一致单独记录，不混入内建门禁。
- HomeAutomation 修改后没有后台 MSBuild 进程。`home_reward_abi` 为 `44/44`，`home_reward_hook_contract.py` 为 `19/19`，`home_sell_contract` 为 5 项通过，`home_mute_independence` 通过。修复未删除任何用户入口或能力。
- GameRuntime 安装流程最后因构建树缺少 `RelWithDebInfo/CabbirdLauncher.exe` 返回失败，因此只能报告插件包同步完成，不能报告宿主安装完成。游戏内启动、卡死、闪退、交易、通知、联机和自动行为仍需用户实机验证。

### 2026-12-23 SpecialKiboDaily 日切修复复核

- 修复 `plugins/SpecialKiboDaily/plugin.cpp` 的跨日日切状态。重置 `ledger.seen`、`normalSeen`、`killedUnits`、两类 baseline 和计数，第一轮扫描重新建立当日库存基线，边界到下一轮扫描之间的击杀不计入新日。
- `cmd /c .temp\\build_special_kibo_persistence.cmd` 退出码 0。`cmake --build --preset windows-relwithdebinfo --target SpecialKiboDaily` 退出码 0，仅保留既有 MSVC 遮蔽/窄化警告。
- 已从 `.build/windows-vs2022/package/SpecialKiboDaily` 同步 `plugin.dll`、`manifest.json`、`locales/` 到常用包。两边 4 个运行文件哈希一致，source/common descriptor 各为 `ABI descriptors 1 mismatches 0`。

## 2026-12-23 ChiyoTeamAuto 同步复核

- `cmake --build --preset windows-relwithdebinfo --target ChiyoTeamAuto --clean-first` 已成功。PowerShell 不识别 `cmake` 时继续使用 `D:/Microsoft Visual Studio/2022/Professional/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe`。
- 本次复核曾发现常用包 ChiyoTeamAuto 仍是旧 DLL/manifest，造成入口夹具 `ABI descriptors 0 mismatches 1`。修复步骤是从 `.build/windows-vs2022/package/ChiyoTeamAuto` 同步 `plugin.dll`、`manifest.json`、`assets/`、`locales/` 到 `game-package/Cabbird/plugins/ChiyoTeamAuto`，随后重新执行 `.temp/current-plugin-descriptor.cmd` 和运行文件 SHA-256。
- 当前 ChiyoTeamAuto 源包与常用包均为 `1/1、0 mismatches`，15 个运行文件哈希一致，`dumpbin /exports` 可见 `CabbirdPluginEntryV1`。`.temp/chiyo_coop_contract.cmd` 和 `.temp/chiyo_cancel_run.cmd` 均通过。

### 2026-12-23 ChiyoTeamAuto native-only correction

- `ChiyoTeamAuto` 的生产 target 现在只编译 `plugins/ChiyoTeamAuto/native_impl.cpp`。Lua dispatcher、Lua 模块、Lua 测试和 Lua 资产不进入源码生产路径或运行包。
- 原生入口直接导出 `CabbirdPluginEntryV1`。构建包和常用包均通过 `current-plugin-descriptor.cmd` 的 `ABI descriptors 1 mismatches 0`，15 个运行文件递归 SHA-256 一致，DLL SHA-256 为 `467370285CA40DB994F95A62EDD32C20E8A64B50E5A02D731E9F5104106C3751`。
- `chiyo_coop_contract.cmd`、`chiyo_cancel_run.cmd`、`chiyo_policy.cmd`、`rotation293.cmd` 已通过。离线合同不代表游戏内联机、轮转、卡死或闪退已验证。

### 2026-12-23 增量同步记录

- `SpecialKiboMarkers` 与 `ChiyoTeamAuto` 重建后，使用 `.build/windows-vs2022/package/<插件>` 作为唯一源，递归同步 manifest、locales、assets/profile 与 DLL 到 `game-package/Cabbird/plugins/<插件>`，再执行 SHA256 与 `current-plugin-descriptor.cmd`。开发产物 `.pdb/.lib/.exp` 不复制到运行包。
- `PerformanceTuning` 曾出现 package 与 game-package 的 `zh-TW.json` 内容差异，已从当前主构建产物重新同步并复核。今后不能只核对 DLL，必须递归比较所有运行资源。

### 2026-12-23 续接最终核对

- 第二批常用包结果记录于 `.temp/package-batch2-result.txt` 和 `.temp/package-batch2-sha256.json`。报告为 12/12 描述符握手通过、29 个运行文件增量复制并验证哈希一致；不等价于插件行为通过。
- 最终离线门禁已重跑：全插件 `tools/check_plugin_i18n.ps1`、`tools/check_plugin_profiles.ps1`、`git diff --check` 均退出码 0。
- `SpecialKiboDaily` 已登记生产 target。若 PowerShell 找不到 `cmake`，从 `.build/windows-vs2022/CMakeCache.txt` 读取并验证 `CMAKE_COMMAND:INTERNAL`，然后使用该完整路径执行 `--build --preset windows-relwithdebinfo --target SpecialKiboDaily`。日报专项离线入口为 `.temp/build_special_kibo_persistence.cmd`，覆盖宿主存储、迁移、日切、明细往返和重启恢复。

### 2026-12-23 最终包同步复核

- 首轮递归比对发现 source package 对 14 个内建插件缺少 DLL，尽管目录中的 manifest 和资源已更新。此时常用包仍混有旧 DLL，不能沿用以前的全包一致结论。
- 使用现有 `windows-vs2022` 构建树补建 `AlwaysCrit`、`AppearanceSuite`、`AppearanceTools`、`AutoLoot`、`AutoPuzzle`、`AutoShop`、`BackgroundMute`、`BetterPose`、`BossKibo`、`BuffTools`、`CameraTools`、`CaptureBook`、`CaptureNotify`、`CharacterScale`，并再次构建 `ChiyoTeamAuto`。15 个 target 均生成 package DLL。
- 从 `.build/windows-vs2022/package/<插件>` 同步到 `.build/windows-vs2022/game-package/Cabbird/plugins/<插件>`。本批处理 114 个运行文件，18 个文件内容发生变化。最终全部 67 个 source package 目录中的 1,272 个运行文件递归 SHA-256 一致，缺失 0、差异 0；常用目录额外保留 `.cache`。开发产物 `.pdb/.lib/.exp/.ilk/.obj` 不复制。
- 以 `current-plugin-descriptor.exe` 对 64 个当前内建插件分别核对 source package 与常用包，均为 `ABI descriptors 64 mismatches 0`。常用目录的额外旧 `AutoMill`、`Capture`、`PlayerCoords` 不计入内建插件握手并保留。旧 `Capture` 单独握手仍报告 manifest author `Azur`、DLL descriptor author `Sakuya`，这是其 2026-12-07 遗留包自身不一致，不是当前 64 个内建包失败。
- 同步和描述符只证明当前构建产物及入口合同，不证明游戏内功能或稳定性。记录文件为 `.temp/package-sync-20261223-targeted.csv`、`.temp/package-descriptor-source-20261223.txt` 和 `.temp/package-descriptor-common-20261223.txt`。

### 2026-12-23 18:06 UTC 当前专项复核

- 离线合同复核命令集为 `.temp/320-egg.cmd`、`.temp/320-affix-filter.cmd`、`.temp/320_panel_test.cmd`、`.temp/320-material.cmd`、`.temp/capture_notify_queue_contract.cmd`、`.temp/capture_shutdown.cmd`、`.temp/capture_order.cmd`、`.temp/capture_catalog_retry.cmd`、`.temp/chiyo_coop_contract.cmd`、`.temp/chiyo_cancel_run.cmd`、`.temp/chiyo_policy.cmd`、`.temp/rotation293.cmd` 和 `.temp/build_special_kibo_persistence.cmd`，本轮全部退出码 0。
- `SpecialKiboDaily` 当前 package 与 game-package DLL SHA-256 均为 `F2046740085A8B284E13A40B73B67004A133AFF4828687EE84C9B5CB11EFBFAF`。使用 `.temp/current-plugin-descriptor.cmd <根目录> SpecialKiboDaily` 对两处包分别核对，均为 `ABI descriptors 1 mismatches 0`。

### 2026-12-24 #328 更新构建与常用包同步

- 从 `.build/windows-vs2022/CMakeCache.txt` 读取并使用 `CMAKE_COMMAND:INTERNAL` 指定的 VS2022 CMake，执行 `--build --preset windows-relwithdebinfo --target SpecialKiboDaily` 与 `--target ExplorationTools`，均退出 0。CMake 按既有 target 自动重新生成，没有新增构建树。
- `pwsh -NoProfile -File tools/check_plugin_i18n.ps1 -Plugin SpecialKiboDaily`、`pwsh -NoProfile -File tools/check_plugin_profiles.ps1 -Plugin SpecialKiboDaily` 和 `cmd /c .temp\build_special_kibo_persistence.cmd` 均退出 0。i18n 对动态日历索引的两个 key 输出 unused 提示，不影响目录校验通过。
- 从 `.build/windows-vs2022/package/{SpecialKiboDaily,ExplorationTools}` 同步运行文件到 `.build/windows-vs2022/game-package/Cabbird/plugins/{SpecialKiboDaily,ExplorationTools}`，使用 VS2022 CMake `-E copy_if_different`；排除 `.pdb/.lib/.exp/.obj/.ilk`。10 个源包运行文件 SHA-256 `missing=0 different=0`，两边 descriptor 各为 `ABI descriptors 2 mismatches 0`。
- descriptor 检查只调用 DLL 的 `CabbirdPluginEntryV1`，不调用 `on_load/on_start`，也不验证游戏行为。常用目录仍保留本机配置、状态、缓存和额外旧插件。
- 发布仍必须按 Git 小节重新 fetch，确认 `upstream/main` 是目标分支祖先、`origin/main` 可普通快进，并确认新 tag 可用。标签触发、Actions 成功和 Release 资产出现分别记录，不混为一项。
- 本轮整合提交 `139d36159e8c86cda5180f76c352d3c8f88e1a72` 已普通快进推送 `origin/main`；推送后 `origin/main` 等于 HEAD，`upstream/main...origin/main=0/324`。后续 tag/Actions/Release 只按实际查询结果记录。

### 2026-12-24 v1.6.17 发布核验

- 推送提交 `e1d07e19afc0c19bf0054540cf354232c027b844` 后推送 tag `v1.6.17`。tag 解析到 `acd8c3e66dd783400f5935d20a6b25e84105a682`，发布构建 workflow 为 `51514060414`。
- `gh run view 51514060414 --repo CarolBcsi/Cabbird` 显示 Build、Package runtime/SDK/tools、Upload release archives、Upload debug symbols 均成功；`gh release view v1.6.17 --repo CarolBcsi/Cabbird` 返回公开非草稿 Release，资产为 runtime、SDK、tools 三个 ZIP。runtime ZIP SHA-256 为 `8e3e160fa78650ae1d6957509ad3d5459dd6572479dcc97f86b1843720aaf2fa`，SDK 为 `f28028c1810dcdafbc8e353149fbcc32c4032e91ce94b1618406f2fcce8800f4`，tools 为 `23bcff6beb5bf7885a15fdbad346b13e94f303ae2114ffb0145fb013f7e8822f`。
- `main` workflow `51513904444` 在本次核验时仍为 `in_progress`，后续需按 `gh run view 51513904444 --repo CarolBcsi/Cabbird` 复查最终结果。tag 发布成功不代表 `main` workflow 已成功，也不代表游戏内验证通过。

### 2026-12-24 upstream/main merge 87c5557

- 使用 `git fetch upstream --prune` 后，`upstream/main` 为 `87c555717e53`，相对本地新增 4 个上游提交。使用 `git merge --no-commit --no-ff upstream/main` 完成真实三方合并，冲突解决后提交 `b605189f`。未使用 `merge -s ours`，未覆盖本地功能。
- 受影响 target 使用现有 `windows-relwithdebinfo` preset 构建：`SpecialKiboMarkers`、`SpecialKiboDaily`、`EggHud`、`StoryTools`，均成功。检查命令 `tools/check_plugin_i18n.ps1` 和 `tools/check_plugin_profiles.ps1` 对 SpecialKiboMarkers/SpecialKiboDaily 均退出 0，`git diff --check` 退出 0。
- 从 `.build/windows-vs2022/package/{SpecialKiboMarkers,SpecialKiboDaily,EggHud,StoryTools}` 同步到 `.build/windows-vs2022/game-package/Cabbird/plugins/`，共复制 22 个运行文件，递归 SHA-256 复核 `missing_or_different=0`。不复制 `.pdb/.lib/.exp/.obj/.ilk`。
- 开放 PR #339/#342/#344 尚未进入 upstream/main，本轮不构建、不合并、不发布它们。#344 触及 launcher/manual_map 和在线 MOD 引擎，必须先完成架构与许可审查。

## 2026-12-23 当前有效状态覆盖

以下内容优先于本文件中的旧快照。

- HEAD 93add9e 已真实合并 upstream/main ea110b28，祖先检查通过，upstream/main...HEAD 为 0 / 268。新增上游提交为 #306、#305、#331、#326。
- HomeAutomation 1.6.20 奖励 Hook 已修复为对象指针，离线 ABI/回调合同通过。照护面板已接入 plugin.cpp，HomeAutomation target、i18n、Profile 检查通过，847 个运行文件已同步常用包并逐项 SHA256 一致。
- 游戏内验证由用户自行完成。本项目不把游戏启动、照护、播种、设置重载、交易、卡顿或闪退的现场结果写成已验证。用户反馈后再按日志和转储修源码。
- 全插件功能完整性和开放 PR #305/#317/#320/#328 仍是源码审查任务。#328 只读审查，尚未移植。
- 工作树中的既有修改、删除和未跟踪文件必须保留。当前未提交、未推送、未发布。
- 2026-12-23 提交发布记录：GameRuntime 已重新执行官方安装命令，`.build/windows-vs2022/game-package/CabbirdLauncher.exe` 与 `Cabbird/Cabbird.Core.dll` 均存在。提交链为 `d43f950` → `0058da8` → `7be13cc`，其中 `7be13cc` 修复了 `KiboRelease/manifest.json` 被合并冲突误删导致的 CMake 配置失败。
- `7be13cc` 已普通 fast-forward 推送到 `origin/main`，并推送标签 `v1.6.15`。`v1.6.14` workflow 失败，`v1.6.15` workflow 在记录时仍运行，Release 资产尚未可见。只有 workflow 成功且 `gh release view v1.6.15` 能看到资产后，才可记录为已发布。
- `v1.6.15` 远端首次构建失败的直接错误是 `HomeAutomation/workshop_panel.hpp` 使用已删除的 `goodsMode/goods/goodsLeft` 字段。删除重复旧版 Resume/Save/Restore 块后，本地 `cmake --build .build/windows-vs2022 --config RelWithDebInfo --target HomeAutomation --parallel 4` 成功。该修复尚未进入 `v1.6.15` 标签，必须提交并推送修复后重新触发发布。
- 修复提交 `81247f7` 已推送 `origin/main`，并执行 GameRuntime 安装，HomeAutomation/plugin.dll 已更新到常用包。`v1.6.16` 标签已推送，发布 workflow 结果尚未完成，不能把 `v1.6.16` 写成已发布。

## 2026-12-24 PR #336 构建与包复核

- 在现有 `.build/windows-vs2022` 树使用 `CMAKE_COMMAND:INTERNAL` 指向的 VS2022 CMake 执行 `--build --preset windows-relwithdebinfo --target ButterflyBatExtermination`，target 构建成功。
- `pwsh -NoProfile -File tools/check_plugin_i18n.ps1 -Plugin ButterflyBatExtermination` 通过，目录覆盖 29/29；`pwsh -NoProfile -File tools/check_plugin_profiles.ps1 -Plugin ButterflyBatExtermination` 通过。
- 构建包 `.build/windows-vs2022/package/ButterflyBatExtermination` 与常用包 `.build/windows-vs2022/game-package/Cabbird/plugins/ButterflyBatExtermination` 均有 7 个运行文件。最终复核发现常用包的 `plugin.dll` 与 `locales/zh-CN.json` 落后，使用同一 CMake 的 `-E copy_if_different` 同步后，7 个运行文件逐项 SHA-256 一致。`.temp/current-plugin-descriptor.exe` 对两处分别报告 `ABI descriptors 1 mismatches 0`。
- 以上是构建、包资源和入口 descriptor 证据，不执行插件 `on_load` / `on_start`，不代表游戏内路线、伤害、刷新或稳定性验收。实机验证由用户进行。
- 本地整合提交为 `057407c`，目标分支 `codex/upstream-jp-adaptation`。刷新后 `upstream/main=ea110b28`，`upstream/main...HEAD=0/310`；`origin/main...HEAD=0/6`。本轮未推送、未发布，远端 PR #336 仍 OPEN。
