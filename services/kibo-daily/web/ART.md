# 蓝源日报的图鉴和图片

抽卡角色头像沿用已配置的公开攻略站图源开关与白名单。只对有资料的角色编号加载小图。已知缺图的编号 199002、未知编号和灵子不套其他角色的图片，始终保留名称或编号。本服务不收录或转发玩家上传的头像。

网站只提供展示资料，不参与游戏事件认定。原始游戏美术和名称的权利归相应权利方。站点是玩家社区项目。上线方需持续遵守 [日服二次创作指引](https://home.azurpromilia.jp/terms/guidelines) 与各站点的使用条件，源站要求停用时应停止引用。

## 栏目图片

攻略封面和前后篇缩略图按主题复用[日服官网](https://azurpromilia.jp/)公开的世界风景和角色宣传图。32 个栏目各有独立主图。部分栏目使用 [Azur Promilia Wiki](https://azurpromiliawiki.net/) 的游戏场景或奇波透明插画，保留画幅并与场景分层，避免把小图裁成半身。图片直接来自游戏网站，前后篇延迟加载。文字标题和操作不依赖图片到达。图鉴列表每页仅提高开头四项的优先级，商店仅提高前三项，综合搜索按需加载。

## 在线页面

启用 `KIBO_GUIDES=1` 的镜像使用以下公开来源。

| 来源 | 页面如何使用 | 失配时的行为 |
| --- | --- | --- |
| [中文 BWIKI 奇波一览](https://wiki.biligame.com/ap/奇波一览) | 读取奇波编号、名字、同编号的 100px 缩略图地址 | 保留旧索引，拒绝不一致的图片编号 |
| [攻略 Wiki 中文图鉴](https://azurpromiliawiki.net/zh-cn/kibo/)和[日文图鉴](https://azurpromiliawiki.net/ja/kibo/) | 首页主视觉，补充按链接编号匹配的新名字与单张 WebP | 不按列表次序或相似名称猜图 |
| [Ennead 日服图鉴](https://promilia.ennead.cc/ja/kibo) | 按资料中的实际编号查日文名和图标路径 | 不接受用另一个物种编号或变体文件替代的图片 |

初始名称表按日服 35107086 的 259 项物种、94 项蛋和 24 项彩色因子映射。外站版本可能领先，也可能落后。初检时 BWIKI 有 204 个一致的缩略图，攻略 Wiki 的 211 项中另有 7 个同编号资源，其中 500322、500323、500324 超出本机版本。Ennead 的 247 项里有 237 个独立同编号图标。各来源有重叠，数量不能相加。新编号在没有名称时仍能独立统计和检索。蛋池、固定词缀、保底、种类认定和天赋品质只按游戏证据更新。

- 首次浏览网页触发异步索引刷新，图鉴与卡池正常更新间隔为 24 小时，官方资讯与视频目录为 1 小时。没有网页访问时不轮询，上传和游戏内查询不会触发。刷新只访问固定的公开图鉴地址，不传入检索词、服区或日报。目录读取上限为每个页面解压后 3 MiB，日服公告预览单张原图上限为 6 MiB。不会执行源站脚本或采用来源不明的地址。
- 单卷部署把小型名称索引和最后一次检查时间写入 `/var/lib/kibo/labels/catalog.json`。目录独立于数据库权限。其他部署可把 `KIBO_GUIDE_CACHE` 设为服务可写的固定文件，留空时索引仅在内存中。索引缺失时先展示随版本核实的名称，无需等待网络。统计服务不依赖图源可用性。
- 主视觉由浏览器直连公开攻略站。人物头像先访问本站同编号的 `/icons/编号.webp`。服务仅按目录中该编号的固定候选地址获取图像，按 BWIKI、攻略 Wiki、日服图鉴依次尝试。拒绝不在目录的编号、错误格式、动画和过大文件。缩略图重编码为不超过 100 × 100 的 WebP，去掉元数据，按需在进程内复用，最多 320 张、每张最多 16 KiB。成功后 24 小时可更新，短时断源沿用已有图片。无可用缓存且全部失败时才交给浏览器按已核对的外站原图地址再试，不接收访客提供的 URL。
- 头像在浏览器缓存 30 天，图鉴列表用延迟加载。大图和回退直连时图源可见访客的网络地址，页面关闭 Referer，只允许指定的图片主机。没有第三方脚本或追踪像素。游戏内 API、上传、数据库、持久卷和 Git 都不存放图片或音频。费用估算需区分本站头像出站、外站直连和浏览器的复用。
- 关闭 `KIBO_GUIDES` 并不提供单独素材目录时，网页展示无外部请求的文字布局。仅本机或经授权的资源可使用可选 `web/art/` 或 `KIBO_ART_ORIGIN`，优先按完整目录校验。默认 Git 与 Docker 上下文都排除本机美术。需要完全离线时同时清除外部来源配置。

## 期刊样式与资讯来源

- 首页、侧栏、推荐轮播、文章页与翻页来自 [Solitude 4.0.0](https://github.com/everfu/hexo-theme-solitude/tree/982b29d26bf7f7f2636263de62b757e299f3806f)。保留作者与 [Apache 2.0 许可](solitude.LICENSE)，在 [solitude.hpp](solitude.hpp) 标记样式调整。模板用 C++ 适配游戏日、服区和样本公开规则。全屏首图、分类、目录和移动阅读的设计还参考了 [Redefine](https://redefine.ohevan.com/)、[安知鱼](https://hexo.anheyu.com/)、[Butterfly](https://butterfly.js.org/) 和 [Volantis](https://volantis.js.org/examples/)。
- 标题使用 [975 圆体](https://github.com/lxgw/975Yuan/releases/tag/26.07.26) 的 WOFF2 子集 Journal Round，保留 [OFL 许可](journal.LICENSE)。字号随窗口调整，未收录的字交给系统字体。界面图标源自 [Lucide](https://lucide.dev/)，保留[原许可](lucide.LICENSE)。构建镜像将这些许可放入 `/usr/share/doc/kibo-daily/`。
- 插画取自[日服冒险笔记](https://azurpromilia.jp/world/adventure-note)和官方公开的 TapTap 内容。公告核对[日服官网](https://azurpromilia.jp/news/list)与[国服官方动态](https://www.taptap.cn/app/593829/topic?type=official)。日服最多缓存三张压缩预览，最长边 672 像素，单张不超过 96 KiB，缓存在进程内。国际服保留[繁中官网](https://azurpromilia.jimi-global.com/home/)和[韩服公告](https://azurpromilia.nexon.com/news/notice)各自的入口。
- 影像栏读取日服、繁中、韩服的官方频道公开目录，国服取自官方动态。页面只延迟加载缩略图，点击后再前往来源站播放。语言切换不会改写原文标题。图鉴与卡池在现有数据契约内按编号更新，缺资料时保留可核对的名称或编号。来源改变结构时复核解析器和图源白名单。

## 图形和动效

翻页图鉴显示本组数量和分母，书页上的星形游标按真实百分比定位。选中类别可查看该类公开行中记录最多的一项，并列时标明并列，只展示一项。各物种有效天数可不同。物种、角色和灵子沿用图鉴 ID 匹配，缺少对应图像时只使用文字或类别符号。时间图按公开日或小时绘制，缺失值断开，排名相等的点重合。几何坐标由 C++ 输出，浏览器用 CSS 投影，关闭脚本仍可阅读和翻页。

插画版从[日服官网](https://azurpromilia.jp/)公开资源加载星纹和纸纹，从[攻略 Wiki](https://azurpromiliawiki.net/zh-cn/kibo/)使用叶狐、看板角色和林地插图，从[日文图鉴](https://promilia.ennead.cc/ja/kibo)加载游戏菜单与元素徽记。装饰角色不代表统计样本。其余功能图标沿用 Lucide Static 1.96.0 字体的 23 个字形子集，见 [Lucide 许可](lucide.LICENSE)。站外图源可能随版本调整。

用[动廊动效库](https://donglang.linter.top/library/)和[学习对比](https://donglang.linter.top/library/?view=learn)检验动作的用途。首页题签用字符解码，副题逐字显示，文章标题用遮罩与扫光。分类页借鉴[立体书](https://donglang.linter.top/effects/book-3d/)，正文用滚动揭示、目录联动与行列高亮。导航、搜索、按钮、图像和页尾分别用局部反馈。没有嵌入外站运行代码。

同源 [motion.js](motion.js) 负责图内光照、导航图标吸附、指针与焦点所在列的联动和离屏休眠。页面安全策略仅允许同源脚本。指针位置只在当前页面短暂参与绘制，不写入存储或发送。关闭脚本后仍可选日期、切换分类、展开明细。减少动态效果时保留静态读数。

封面上的星光和潮汐在静止后停在当前画面，切景或回到封面可以继续。首页的轮播图片和标题通向同一篇文章，键盘读者可以直接选择标题。支持延迟渲染的浏览器可推迟载入下方图片，给首屏背景和文字留出带宽。文章和链接保留原位。

日期回放按页面给出的顺序逐日切换。光沿已有的排名连线行进，只照亮通向当前日期的一段。停留时不重绘其他日期，暂停、切换标签页或滚出画面时保留进度。点选日期后可以用方向键前后查看。

## 逐日对照

野外、孵化、抽卡、记忆拆封共用一张日表。依据 [GOV.UK 表格规范](https://design-system.service.gov.uk/components/table/)分清行列标题、右对齐数值，借鉴 [Datawrapper 的固定表头与行内图形](https://www.datawrapper.de/blog/new-table-tool-barcharts-fixed-rows-responsive-2)，用同一横向刻度的点线把变化放在日期和总数之间。立体表现留给主图和翻页。表格去掉浮起、厚边和反光，以免干扰横读。

切换构成、数量和样本时保持日期顺序。只看标记日时隐藏连线，差值仍比较相邻自然日。前一天缺记录，差值留为破折号。窄屏切换到构成视图可横移，日期始终可见。标记只在当前页面生效。

首页切换头图借鉴动廊的[百叶窗](https://donglang.linter.top/effects/blinds-swap/)，文章封面借鉴[局部放大](https://donglang.linter.top/effects/lens/)，取原图局部，保留原链接和键盘操作。

### 阅读与对照

以下效果参考[动廊公开演示及来源说明](https://donglang.linter.top/credits/)，按本站实际控件自行实现。预览目录里的同类变体共用一个操作，外站演示代码、字体和图像均不随日报分发。

| 界面 | 参考动作 | 在日报中的用途 |
| --- | --- | --- |
| 封面与标题 | [标题收拢](https://donglang.linter.top/effects/profile-header-shrink/)、[逐行遮罩](https://donglang.linter.top/effects/line-mask-reveal/) | 以实际断行揭示标题。进入正文后让封面的图文退到上方 |
| 导航与目录 | [当前栏目](https://donglang.linter.top/effects/nav-active-label/)、[阅读光迹](https://donglang.linter.top/effects/tracing-beam/)、[边缘渐隐](https://donglang.linter.top/effects/scroll-edge-fade/) | 目录跟随可见章节，窄屏菜单依次展开。可横向滑动的日期列只在有后续内容的一侧淡出，键盘定位时取消遮罩 |
| 数量、构成与逐日趋势 | [连线光点](https://donglang.linter.top/effects/connector-beam/) | 前缘沿用服务端给出的刻度。光点只在有连续记录的区间内行进，缺读和单独一天都不跨接。密集点只在垂直方向错开，明细保留准确值 |
| 日期标记 | [飞向目标](https://donglang.linter.top/effects/add-to-cart-fly/)、[选中反馈](https://donglang.linter.top/effects/like-heart-burst/) | 勾选日期后，星光飞向同屏的“只看标记日”开关。标记只影响当前页面的筛选 |
| 图鉴与技能 | [卡片反光](https://donglang.linter.top/effects/holographic-card/)、[指针跟随](https://donglang.linter.top/effects/cursor-follower/) | 只有当前图像倾斜，名称、来源和链接保持原位。指针停下后星点消隐，不记录或发送指针信息 |

初始六维按表内同一档位高亮。可用指针、触摸或打开只数明细后用键盘逐行查看。总资质、皇冠、天赋分别使用自身的样本和分母。图形高亮不修改选择或统计。关闭脚本时原生链接、筛选、日表和只数明细仍可用。

## 日报图鉴与封禁观察

孵化页采用 [图鉴中的奇波](https://azurpromiliawiki.net/img/deco/k_downybrinny.webp) 和[场景插画](https://azurpromiliawiki.net/img/deco/sc_chen.webp)。[阅读物](https://promilia.ennead.cc/images/ui/icon/readings/tex_icon_readings_charlulu03.webp)用于资料页和社区报告。[国服场景素材](https://webstatic.manjuu.com/web/static/azurpromilia.manjuu.com/assets/tree-bg-C1hFPXjp.png)、[地图向导](https://webstatic.manjuu.com/web/static/azurpromilia.manjuu.com/assets/map-mascot-B-yLW-1M.png)与[背景点缀](https://webstatic.manjuu.com/web/static/azurpromilia.manjuu.com/assets/decoration-DOhy1SVA.png)取自游戏官方网站。图片权利归原权利人。未收到分享时，物种图鉴仍可查询，图鉴展示与玩家统计分开。

分布页的线束连接项目与共同百分比刻度。选择项目后，图鉴、线束和逐日名次以同一类别联动。投影使用浏览器画布，仅在入屏、尺寸变化或选择变化时重绘。无脚本时仍保留原生控件、准确读数和原始时间曲线。切换日表时移动下划线，展开明细时从折页处展开。减弱动态时停用过渡。

## 栏目预览与日期导航

宽屏导航选取各栏目的游戏场景作小预览。浏览日报首页时，日期点位按该栏目逐日数量与本期单日峰值定位，选择后进入同服同日。缺测留空，横向滑动可查阅 30 日视图。数字只翻入实际值。封禁观察的圆点、菱形分别对应表头的两列，按该组分母独立定位，不连接成事件轨迹。加载不到外站视频缩图时使用游戏场景，保留原题、平台和外链。

在手机上，功能表将同一行的数轴放到名称和数字下方。圆点和菱形上下错开，横向位置仍对应原始占比。若两个值相同，也能看清两个标记。插件名称保留在可展开的标题中，便于查看长清单时确认当前分组。

对照家园工种时，派驻候选可用[拖动排序](https://donglang.linter.top/effects/drag-reorder/)临时调整，键盘保留移动按钮。阅读图鉴与日历时，[波浪进度](https://donglang.linter.top/effects/wavy-progress/)只显示文档读到的位置。勾选成就用[轻量散射](https://donglang.linter.top/effects/confetti-burst/)标示刚刚完成的那一项。恢复勾选、切换账号页和减弱动态时保持安静。

## 核验

比对相同 ID 的中文名、日文名、图片和游戏记录，检查同名异种、来源间名称差异、只有编号的新品以及失效图片。确认网络异常时仍能使用搜索、聚合和读数。公开报表不提供玩家姓名、坐标或单人身份。页面中的演示数据仅用于本机验证，不能进入公开库。
