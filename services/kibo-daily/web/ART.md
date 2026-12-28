# 蓝源日报的图鉴和图片

抽卡角色头像沿用已配置的公开攻略站图源开关与白名单。只对有资料的角色编号加载小图。已知缺图的编号 199002、未知编号和灵子不套其他角色的图片，始终保留名称或编号。本服务不收录或转发玩家上传的头像。

网站只提供展示资料，不参与游戏事件认定。原始游戏美术和名称的权利归相应权利方。站点是玩家社区项目。上线方需持续遵守 [日服二次创作指引](https://home.azurpromilia.jp/terms/guidelines) 与各站点的使用条件，源站要求停用时应停止引用。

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

分类曲线左侧列出各项数量和占比，右侧共用百分比刻度。选中标签可在重叠处突出对应的曲线。时间图按公开日或小时绘制，断点表示没有可公开的值。逐日回放只比较有公开数据的日期。数据和坐标由 C++ 生成，SVG 与 CSS 在浏览器内绘制。图形参考[动廊](https://donglang.linter.top/library/)和 [SVGAnimate](https://svganimate.ai/zh/tools/data-visualization-animation) 的运动表现，自行实现，不加载第三方组件。

物种比较和逐日扇形图按 Chris Westlake 的 [The IMDb Explorer](https://public.tableau.com/app/profile/westlake.cjw/viz/TheIMDbExplorer/TheIMDbExplorer) 两个视图重新实现。[Iron Viz 2024 决赛记录](https://www.tableau.com/blog/2024-iron-viz-championship) 与[作者讲解](https://www.tableau.com/learn/webinars/behind-build-chris-westlake)提供构图和交互背景。散点横轴使用各物种公开只数除以其对应日报份数。扇形按六天分组，以公开日计算均值，保留缺测。未嵌入工作簿、原站图片或样本数据。

日服蛋候选参考[《探物志》知识星图](https://www.calsp.cn/2026/10/22/bulletin-202610-02/#:~:text=探物志)，按游戏配置分组显示，保留原有列表和公开门槛。投影位置、远近不编码出率。小屏改为双列。

同源 [motion.js](motion.js) 按动廊的[跟随光圈](https://donglang.linter.top/effects/cursor-follower/)与[图片轨迹](https://donglang.linter.top/effects/image-trail/)公开示例参数实现光标反馈，图像取自页面已加载的游戏图像。页面安全策略仅允许同源脚本。指针位置只在当前页面短暂参与绘制，不写入存储或发送。关闭脚本后仍可选日期、切换分类、展开明细。减少动态效果时保留静态读数。

## 核验

比对相同 ID 的中文名、日文名、图片和游戏记录，检查同名异种、来源间名称差异、只有编号的新品以及失效图片。确认网络异常时仍能使用搜索、聚合和读数。公开报表不提供玩家姓名、坐标或单人身份。页面中的演示数据仅用于本机验证，不能进入公开库。
