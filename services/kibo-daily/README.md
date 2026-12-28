# 奇波日报社区统计

本目录提供一套独立 C++20 服务。它接收玩家选择分享的游戏日汇总，用 PostgreSQL 保存匿名统计和去重回执，直接输出中文网页与 JSON。玩家个人档案、当日记录和未成功提交的历史留在本机。服务与 Cabbird 插件构建分开，不要求游戏进程、浏览器脚本、账号登录或玩家密钥。

站点选型与用户规模见[容量估算和 Railway 部署](CAPACITY.md)，图片授权和部署见[网页素材](web/ART.md)。

## 部署前先确定边界

- 准备独立的 PostgreSQL 17 或兼容版本、受信任的根证书和支持 Docker 的 Web 主机。两者尽量选相近地区。HTTP 入口只需 HTTPS 443。应用要能连接数据库的实际 TCP 端口，或位于同一私网。只能向外发送 HTTP/HTTPS 请求的平台不能直接运行这套 [libpq 客户端](https://www.postgresql.org/docs/17/protocol.html)。
- 连接 PostgreSQL 时始终使用 [verify-full](https://www.postgresql.org/docs/17/libpq-ssl.html) 并要求 TLS 1.2 或更新版本。TLS 验证失败时检查主机名、证书、系统时钟和网络。使用直接连接或会话池，保留事务锁、会话锁和预备语句。事务池和按次调用的数据库 HTTP 接口不适用。
- 上传入口为 `https://你的域名/v2/daily`，浏览器入口为同一站点的 `/`。玩家只需要 HTTPS 地址。请勿给玩家提供数据库密码、管理权限、数据库端口或专用登录串。站点启用前确认主机的隐私、预算、网络及素材授权。
- Docker 上下文默认排除 `web/art/`，无素材时网页自动使用无图布局。公开仓库、云构建源目录、对象存储和 CDN 里的文件还需分别核对，`.dockerignore` 只能限制 Docker 构建上下文。未确认可分发的游戏图片仅在本机使用。
- 免费套餐和供应商验证方式可能改变。不要把注册时免绑卡理解为自动获批、稳定在线或容量保证。以下步骤没有为你创建任何云端资源。

## 小范围试用 Aiven PostgreSQL 与 Render Free

### 创建普通数据库角色

1. 选择 [Aiven PostgreSQL Free](https://aiven.io/docs/products/postgresql/concepts/pg-free-tier)，在服务概览记录实际主机名、端口和数据库名。默认库通常为 `defaultdb`，端口以控制台为准。下载该项目的 [CA 证书](https://aiven.io/docs/platform/concepts/tls-ssl-certificates)，保存为 PEM。仅使用公开证书，无需 CA 私钥。
2. 通过 `psql` 使用 `avnadmin` 管理数据库。[Aiven 管理角色](https://aiven.io/docs/products/postgresql/concepts/dba-tasks-pg)可以管理用户与数据库。日常服务只连专用普通角色，不要求超级权限、扩展、计划任务或外部脚本。可在可信终端设置 `PGHOST`、`PGPORT`、`PGDATABASE`、`PGUSER`、`PGSSLMODE=verify-full`、`PGSSLROOTCERT` 后运行 `psql -X -W`，按提示输入密码。避免把密码写在命令、URL、Git、截图和日志中。
3. 在管理连接中执行下列命令。`\password` 是 psql 的交互命令。在数据库名不同的项目中替换 `defaultdb`。

```sql
CREATE ROLE kibo_service LOGIN;
\password kibo_service
GRANT CONNECT, CREATE ON DATABASE defaultdb TO kibo_service;
```

4. 使用 `kibo_service` 重新登录同一空库。由该角色建立私有 schema，避免要求管理角色拥有切换到应用角色的权限。若准备从旧站恢复数据，请先跳至[迁移流程](#迁移与停写)，直接恢复带 schema 的归档。

```sql
CREATE SCHEMA kibo_special;
REVOKE ALL ON SCHEMA kibo_special FROM PUBLIC;
```

5. 回到管理连接，执行 `REVOKE CREATE ON DATABASE defaultdb FROM kibo_service;`。应用仅需连接库、使用自己拥有的 schema 及其中的表和索引。若服务提供 IP 访问控制，可按[主机实际出口地址](https://render.com/docs/outbound-ip-addresses)限制准入，保留已授权的运维通道。供应商项目角色、网络访问与数据库 SQL 角色分别检查。

### 一份 Blueprint 启动 Web 服务

1. 选择含仓库根目录 [render.yaml](../../render.yaml) 的分支，按 [Render Blueprint](https://render.com/docs/blueprint-spec) 创建服务。配置只声明一个 `plan: free` 的 Docker Web Service，不创建磁盘、数据库或后台收费服务。根目录为 `services/kibo-daily`，Dockerfile 和构建上下文相对于该目录。关闭提交后自动部署，后续更新时主动选择要部署的版本。若手动创建，选择同一路径、Docker 和 Free，健康检查 `/healthz`，`HTTP_WORKERS=4`，`DB_WARN_MIB=650`。服务读取平台分配的 `PORT`，镜像在容器内绑定 `0.0.0.0`。
2. Blueprint 的三项 `sync: false` 初次部署时手填。后续调整或轮换在 [Render 环境与密钥配置](https://render.com/docs/configure-environment-variables)中完成。只有运行时的应用进程需要这些值。

| 变量 | 填写内容 |
| --- | --- |
| `DATABASE_URL` | `postgresql://kibo_service@数据库主机名:实际端口/defaultdb`，使用证书对应的完整主机名，省略密码 |
| `DATABASE_PASSWORD` | 专用登录角色的密码，直接作为受保护变量填入，无须 URL 转义 |
| `DATABASE_CA_PEM` | 项目 CA 的完整公开 PEM，包含开始和结束行。支持真实换行，也支持用字面量 `\n` 分隔 |

3. 在自己的域名上检查 `/healthz` 返回 200，`/v2/stats?region=jp&source=3` 能读取数据库，再检查 `/`。健康检查只确认应用能响应。接收是否成功以同一次 HTTP 提交得到 204 为准，聚合稍后发布。新库尚未达到公开门槛时应显示空状态。检查代理是否按预期追加来源地址，再确认 `TRUST_PROXY_HOPS` 的取值。
4. 避免用外部轮询保持免费实例常驻。[Render Free](https://render.com/docs/free)的 Web 实例在空闲约 15 分钟后可能休眠，唤醒约需一分钟。工作区每月共享 750 个免费实例小时，构建、带宽与外部服务访问量还有独立限制。长时间高流量访问外部数据库可能导致暂停。Render 免费 PostgreSQL 有到期限制，长期历史应使用持久数据库。

[Aiven 免费计划](https://aiven.io/free-postgresql-database)列出免卡、1 GB 磁盘和包含网络费用。[限制说明](https://aiven.io/docs/products/postgresql/concepts/pg-free-tier)列出最多 20 个数据库连接且没有连接池。默认 4 个请求线程外还需为汇总、启动、迁移和平台维护保留余量。可先在数据库执行 `SHOW max_connections;`。若平台限制扩容，提前转移历史。大批量跨年补传需要峰值余量。

### 其他外部 PostgreSQL

- [Neon Free](https://neon.com/pricing)列出每个项目每月 100 CU 小时、1 GB 数据库与 5 GB 公开网络传输。额度与暂停条件见[计划说明](https://neon.com/docs/introduction/plans)。用 [SQL 创建普通角色](https://neon.com/docs/manage/roles)。连接名选择不含 `-pooler` 的[直连端点](https://neon.com/docs/connect/connection-pooling)，通常为 5432，按[连接安全说明](https://neon.com/docs/connect/connect-securely)可附加 `?channel_binding=require`。使用系统信任链时，手动部署省略 `DATABASE_CA_PEM`，使用默认 `PGSSLROOTCERT=system`。
- [Supabase Free](https://supabase.com/pricing)列出 500 MB 数据库与 5 GB 未缓存出站流量，闲置项目可能暂停。使用直连或 [Session pooler](https://supabase.com/docs/guides/database/connecting-to-postgres) 的实际主机、端口和账号格式。使用该项目的 [CA](https://supabase.com/docs/guides/platform/ssl-enforcement) 强制 TLS。按[官方 API 权限指引](https://supabase.com/docs/guides/api/securing-your-api)关闭不需要的 Data API，避免公开 `kibo_special`。检查[出口计费口径](https://supabase.com/docs/guides/platform/manage-your-usage/egress)。
- 对应供应商是否要求手机、付款方式或额外验证，以实际控制台为准。上方 5 GB 出站额度不适用于所有数据库厂商。还要核对 Web 主机发往数据库和返回访客的费用。

## Railway 同项目私网

[Railway Free](https://docs.railway.com/pricing/free-plan)列出每月 5 美元资源额度、一个项目、最多三个服务、每服务最多 1 vCPU 与 0.5 GB 内存，以及一个 0.5 GB 持久卷。新账号的 30 天试用和一次性赠额有独立规则，试用结束后按控制台切换 Free、处理超限资源并重新部署。不能把试用资源当作后续的每月额度。

1. 在同一项目、同一环境内创建[原生 PostgreSQL 服务](https://docs.railway.com/databases/postgresql)和 Docker Web 服务。唯一持久卷给数据库。使用 [PostgreSQL SSL 模板](https://github.com/railwayapp-templates/postgres-ssl/blob/main/README.md)，不向公网开放数据库 TCP Proxy。
2. 通过有权限的项目管理通道进入数据库服务，例如[已登录的 Railway SSH](https://docs.railway.com/cli/ssh)。在容器里可用 `psql -X -U "$POSTGRES_USER" -d "$POSTGRES_DB"`，按上文普通角色步骤建库内私有 schema。把 `defaultdb` 换为控制台显示的数据库名称。
3. 从数据库服务读取公开证书 `/var/lib/postgresql/data/certs/root.crt`。仅取公开证书 `root.crt`。也可以使用管理连接执行 `SELECT pg_read_file('/var/lib/postgresql/data/certs/root.crt');`。按[官方镜像说明](https://github.com/railwayapp-templates/postgres-ssl/blob/main/README.md#verifying-the-server)核对证书指纹、镜像版本和证书 SAN。当前模板会把 `RAILWAY_PRIVATE_DOMAIN` 写入证书。若旧镜像路径或域名与证书不匹配，应先核实镜像的受支持配置、更新证书并检查持久卷。
4. 在 Web 服务按[单仓多服务部署](https://docs.railway.com/deployments/monorepo)将 Root Directory 指向 `/services/kibo-daily`。使用该目录 Dockerfile，`DATABASE_URL` 例如 `postgresql://kibo_service@postgres.railway.internal:5432/railway`，主机名取自实际数据库私网域名。设置 `DATABASE_PASSWORD`、`DATABASE_CA_PEM`、`HTTP_WORKERS=3` 和 `DB_WARN_MIB=320`。私网与外网都保留数据库 TLS 及主机名验证。仅给网页生成公网 HTTPS 域名。
5. 通过 `/healthz` 和实际统计查询确认运行。应用与数据库通过[同环境的加密私网](https://docs.railway.com/networking/private-networking/how-it-works)交换数据，无须对公网开放 PG 端口。若要迁移，可在同时具备源或目标数据库访问权限的受信任环境中使用下文命令。不要为一次迁移长期开放公网数据库。

按 [Railway 标准费率](https://docs.railway.com/pricing)，月费用约为 `10 × 平均内存 GB + 20 × 平均使用 vCPU + 0.15 × 卷 GB + 0.05 × 公网出站 GB` 美元。内存和 CPU 要把两个服务的实耗按整月折算。举例，合计平均 0.25 GB 内存、0.05 vCPU、0.5 GB 卷、10 GB 公网出口，约 4.08 美元。若平均内存变为 0.4 GB，其他不变则约 5.58 美元，已超过免费额度。此例只是预算算式，实际收费以平台数据为准。

[Railway 无服务器休眠](https://docs.railway.com/deployments/serverless)关注出站活动，Free 规则描述空闲约 5 至 10 分钟后休眠。启动时立即检查积压，处理完后释放汇总连接。单实例默认等新提交或下一次区域换日才唤醒，不为保活而轮询。HTTP 工作线程不做保活 SQL，下次请求间隔达到 4 分钟时会重新连接。持续收数、访问网页或积压重试都会改变实际休眠时长。休眠期间不能主动清理，唤醒后会继续汇总与封存。

## 在云主机上运行整套服务

需要支持 Docker Compose 的 Linux 主机、已指向主机的域名和可用的 80/TCP、443/TCP。使用 HTTP/3 时还需 443/UDP。检查 DNS 的 A、AAAA 记录与防火墙规则，移除未指向这台机器的错误记录。若只在本机离线测试，请使用下文的回环方式，不要直接启动这一公网配置。

在 `services/kibo-daily` 目录设置域名并启动。也可以把非密钥配置保存到不提交的 `.env`。下列容量是供较大数据库评估的示例，按主机资源调整。

```sh
export KIBO_DOMAIN=daily.example.org
export REPORT_LIMIT=350000
export PAYLOAD_LIMIT_MIB=1536
export DB_WARN_MIB=8192
export HTTP_WORKERS=8
docker compose --profile https config --quiet
docker compose --profile https up -d --build
docker compose --profile https ps --all
```

- [Compose 启动顺序](https://docs.docker.com/compose/how-tos/startup-order/)从一次性的 `provision` 开始。它不接入网络，使用系统 OpenSSL 初始化两条随机密码和数据库专用证书。正常完成后该容器显示退出码 0。PostgreSQL 首次建库时通过 `deploy/init.sql` 创建专用账号。数据库与应用分别通过健康检查后才会启动 Caddy。
- 只有 Caddy 向主机映射端口。Caddy 与应用共用独立内部网络，应用与数据库另用一个[内部网络](https://docs.docker.com/compose/how-tos/networking/)。PostgreSQL 不向宿主映射端口，`pg_hba.conf` 只接受本机 postgres 对等认证及专用服务账号连接指定数据库的 TLS 会话。不要另外发布 5432、10000 或管理端口。
- [Compose 的 https 配置](https://docs.docker.com/compose/how-tos/profiles/)显式启用公网入口。[Caddy 自动 HTTPS](https://caddyserver.com/docs/automatic-https)管理公网证书和续签，并按浏览器声明协商[压缩 HTML 和 JSON](https://caddyserver.com/docs/caddyfile/directives/encode)，优先 zstd，其次 gzip。应用以 UID 65532 在只读文件系统运行，只挂载自己的密码与信任证书。数据库凭据卷由 PostgreSQL 17 Debian 镜像的 UID 999 使用，私钥遵循 [PostgreSQL 文件权限要求](https://www.postgresql.org/docs/17/ssl-tcp.html)。不要随意替换为使用不同 UID 或不同数据路径的镜像。
- 需要保留 `database`、`db-private`、`app-private`、`caddy-data`、`caddy-config` 这些命名卷。普通重建、更新和 `docker compose down` 可保留卷。删除卷会丢失数据库、证书或登录凭据。将有权访问 Docker 的账号视为管理员。
- 数据库自签名证书与公网证书独立，有效期 1,825 天。在到期前安排维护，在同一目录执行 `docker compose --profile https down`，再执行 `RENEW_DB_CERT=1 docker compose --profile https up -d --build`，重新检查健康状态。该变量仅用于这次维护，已有数据库密码不变。使用素材覆盖配置时，维护操作沿用相同的 Compose 文件组合和环境。
- 部署失败时先看 `docker compose ps --all` 和 `docker compose logs --tail=60 app`。`provision` 的一次性成功、数据库健康、应用响应、外部 HTTPS、匿名日报 204 和聚合页正确是六项独立检查。调试时不要把连接串、请求正文、密钥文件或未脱敏的平台日志贴到公共渠道。

## 容量与配置

| 变量 | 默认值 | 用途 |
| --- | --- | --- |
| `DATABASE_URL` | 必填 | 专用数据库、角色、主机名与 TCP 端口，密码另设 |
| `DATABASE_PASSWORD_FILE` | 空 | 从受限文件的第一行读取数据库密码，优先于 `DATABASE_PASSWORD`。Compose 使用这种方式 |
| `DATABASE_PASSWORD` | 空 | 主机提供的服务端受保护变量。密钥轮换后重启实例 |
| `PGSSLROOTCERT` | `system` | [libpq 根证书库或 PEM 文件路径](https://www.postgresql.org/docs/17/libpq-connect.html)，适用于支持挂载私有 CA 文件的环境 |
| `DATABASE_CA_PEM` | 空 | 填写后优先于根证书路径。连接时仅把公开 CA 写入独占临时文件，完成握手后清除。容器临时目录须可写 |
| `PORT` / `BIND_ADDRESS` | `10000` / `127.0.0.1` | 直接运行默认仅监听本机。Docker 服务在容器内绑定 `0.0.0.0` |
| `HTTP_WORKERS` | `6` | 2 至 64 个工作线程。每个最多一个 PG 会话，另给后台、维护、滚动部署留足连接 |
| `KIBO_READ_ONLY` | `0` | 设为 `1` 时只读查询、关闭初始化写入及后台任务，上传返回 503。只用于已有数据库 |
| `FIRST_GAME_DAY` | `2026-11-26` | 最早可收的已结算日，默认对应[日服正式服务公告](https://azurpromilia.jp/news/5190)。不应早于真实可用记录 |
| `JP_UTC_MINUTES` / `CN_UTC_MINUTES` / `GLOBAL_UTC_MINUTES` | `540` / `480` / `480` | 相应客户端版本 04:00 换日的固定 UTC 偏移分钟数，允许 −720 至 840。目前取项目配置，日服以外待对应服核实 |
| `REPORT_LIMIT` | `20000` | 每个游戏日全部服区合计的报告上限，同份更正和幂等重试不新增份数 |
| `PAYLOAD_LIMIT_MIB` | `64` | 每个游戏日规范化后的当前报告字节总额，已转为回执的内容仍占用原有日额度。更正按字节差增减 |
| `HATCH_KEY_LIMIT` | `4096` | 每日所有服区共享的新增分组预算。每种孵化组合按服区、原蛋、词缀、物种计一次。目录外物种以及目录外彩色词条与物种的组合也按服区各占一项。重发不重复计费，撤回不返还 |
| `DB_WARN_MIB` | `380` | 当前数据库达到此值时输出容量预警，重复告警至少间隔 15 分钟。建议低于下方写入保护线 |
| `KIBO_DB_LIMIT_MIB` | `0` | 非零时启用。用 PostgreSQL 返回的当前数据库实际大小判断，达到此值时暂停写入 |
| `KIBO_VOLUME_PATH` | 空 | 非空时检查数据库持久卷的绝对挂载路径。仅适用于应用能直接访问同一挂载的部署。不要拿应用容器的磁盘代表外部数据库 |
| `KIBO_MIN_FREE_MIB` | `96` | 配置上述路径后，可用空间低于该值或无法读取时暂停写入 |
| `KIBO_IDLE_CHECK_MINUTES` | `0` | 默认关闭空闲定时轮询。多副本可选 1 至 1440 分钟，额外检查其他实例中断时遗留的任务。设为 0 时，其他副本可能要到下一次区域换日、启动或接收新报告时才会处理遗留任务 |
| `TRUST_PROXY_HOPS` | `0` | 默认按 TCP 对端限流。仅在受控代理后按可信跳数从 `X-Forwarded-For` 右侧取客户端地址 |
| `RATE_MAX_PEERS` | `65536` | 进程每 60 秒可记录的不同来源散列数，上限 1048576 |
| `KIBO_ART_ORIGIN` | 空 | 可选图片域名，限 HTTPS 主机名，不含路径、端口、凭据或查询参数 |

同一来源每分钟最多 60 次 POST 和 180 次页面或统计读取。短期内存表按进程计数，数据库日预算和去重由全部实例共享。当前 Blueprint 预设一层可信代理。更换入口前核对转发链，参见 [Render 代理说明](https://render.com/articles/how-render-handles-ddos-attacks)。错误配置可能使所有访问共用一个限流桶或信任伪造的转发地址。高流量站点还应在可信入口限制带宽和并发。

### 磁盘空间保护

两个保护条件任一触发就暂停接收。已有库仍可读取已发布统计，上传返回 HTTP 429 和 `Retry-After: 3600`，客户端保留未确认报告。后台在各批事务之间暂停，保留已持久化的待汇总修订。恢复空间后，新的上传可触发继续处理，暂停中的后台最长约 5 分钟重新检查。首次建表仍需要有足够空间。只将数据库大小、卷可用量及保护状态写入日志，不记录请求内容或挂载路径。

同一进程的所有工作线程共用 `pg_database_size` 采样。启用数据库保护时，活跃期间约每 15 秒重新测量，连续接收约 2 MiB 正文、每批累计处理约 1000 份或大型归档批次也能提前触发测量。正常空闲时不为采样单独唤醒。卷检查在接收和各批写入前执行。数据库采样不包括 WAL、其他数据库及文件系统开销，挂载路径也可能显示高于平台套餐的可用空间。单次检查后仍可能有并行写入及较大的在途事务，所以必须给两条保护线都留出余量。

### 成本估算

先按真实日分布分别计算 **单日峰值** 和 **累计回执与匿名日表**。上传的压缩字节、应用发往数据库的 TLS、数据库的返回流量以及网页访问的出站流量要分开记账。以下是本机 Windows 11 专业版、AMD Ryzen 9 7845HX、8 个 HTTP 工作线程、PostgreSQL 17.12 TLS 的合成样本，业务逻辑走实际接收和查询入口。机器和托管环境不同，不能据此承诺云端吞吐。

| 每日 1 万份测试 | JSON 字节 | miniz 9 字节 | 应用发往 PG 字节 | PG 返回字节 |
| --- | ---: | ---: | ---: | ---: |
| 有效空日报 | 1,070,000 | 1,000,985 | 4,368,470 | 2,520,735 |
| 包含孵化、野外窗口和定向对照的一般报告 | 7,250,000 | 2,603,217 | 9,487,721 | 4,329,598 |
| 每份 100 行，含 12 组完整皇冠与六维、定向对照 | 46,750,000 | 7,625,382 | 42,078,649 | 12,432,594 |

三个场景使用同一应用连续模拟换日。统计包括当轮入库、汇总、校验查询和可能同时发生的上一日清理，不含浏览器多次访问的流量。100 行组有 45 行普通捕捉、5 行特殊捕捉、6 行孵化、39 行特殊遇见与 5 行目击死亡。每日上限按规范化内容核算，传输压缩不能等额减少 PG 日预算。

另用两个独立空库按相同条件测试 100 行组。每份使用独立随机模拟回执，覆盖 250 个合成物种编号。两轮均为 8 并发、全部收到 204，全部发布后待处理数为零。以下数据从第一次提交计至发布完成，数据库 CPU 含测试用轻量监控查询。TLS 字节从回环转发计数，未计 TCP 和 IP 包头。两轮运行时已有回执压缩，尚未增加历史聚合压缩。

| 份数 | 压缩上行字节 | 全部 204 秒 | 完成发布秒 | 应用 CPU 秒 | PG CPU 秒 | 应用至 PG 字节 | PG 返回字节 |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10,000 | 7,625,303 | 6.25 | 51.95 | 17.20 | 49.97 | 41,881,733 | 10,974,443 |
| 300,000 | 228,755,130 | 212.77 | 1366.36 | 523.86 | 1533.72 | 1,254,911,685 | 328,607,369 |

两轮单份压缩传输约 763 字节，规范化内容约 3573 字节，默认 64 MiB 日额在这种分布下约能收 1.88 万份。应用峰值工作集分别约 31.19 / 38.64 MB。数据库进程共享内存，直接把各进程工作集相加会重复计数。每 4 秒采样得到的 PostgreSQL 独占驻留内存峰值分别约 102.38 / 104.79 MB，未包含共享区、系统缓存等费用。云端容器预算须按实际整组内存计量。

空库 8.62 MB，1 万份发布后约 44.61 MB，30 万份发布后约 472.32 MB。以下以 30 万份为例。模拟再过一次区域换日，自动清除全部报告正文并归档耗时 47.38 秒。冷回执表与索引约 20.11 MB。此时热表已无正文、没有行，但仍占 455.56 MB，数据库合计约 509.17 MB。随后 PostgreSQL 自动清理，62 秒空闲观测结束时库大小约 125.79 MB，应用与 PG 间没有新增流量或连接。清理速度取决于配置与负载。不可按每份约 67 字节冷回执直接推算当日峰值。上述磁盘数使用 PostgreSQL 的 `pg_database_size`，未计整个数据库集群、事务日志和备份等额外空间。

在 30 天多物种、多种原蛋的模拟数据上，按相同索引、填充率重建的日聚合表从 238.01 MB 降到约 11.52 MB。把这套分布按日期扩展至 365 天，在真实 PostgreSQL 中保留原始分组与索引，合计 132,620,288 字节。实际费用随覆盖的物种数、蛋种、词缀组合和资料完整度变化。这是固定覆盖范围的模拟值。

增加历史聚合压缩后，在新空库再次提交 1 万份同样的 100 行报告。6.14 秒全部返回 204，50.06 秒完成发布。应用与 PG 分别消耗 17.47 和 46.36 CPU 秒，应用峰值工作集 32.34 MB，PG 采样独占驻留峰值 101.76 MB。应用发往数据库 41,930,678 字节，数据库返回 10,974,725 字节。发布后 44.82 MB，模拟换日归档 6.28 秒，归档后 46.89 MB。30 万份使用已有实测库另行验证归档、迁移和查询，未重跑整轮上传。

下表采用十进制 GB，按 30 天和 365 天估算。网络使用上面 1 万份空库测试的单份字节数，30 万一行使用同规模实测。回执使用随机 UUID 与完整摘要的 30 日、7 日或 3 日实表分桶结果折算，各行假设集中在同一服区。末列在回执之外另加上面 365 天的聚合表，不含活跃热表、数据库基线、备份、集群系统文件及冗余空间。

| 日均份数 | 客户端上行 GB/月 | 应用发往 PG GB/月 | PG 返回 GB/月 | 仅冷回执 GB/年 | 回执加日表 GB/年 |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 0.023 | 0.126 | 0.033 | 0.040 | 0.172 |
| 5,000 | 0.114 | 0.628 | 0.165 | 0.128 | 0.260 |
| 10,000 | 0.229 | 1.256 | 0.329 | 0.227 | 0.360 |
| 100,000 | 2.288 | 12.565 | 3.292 | 2.426 | 2.559 |
| 300,000 | 6.863 | 37.647 | 9.858 | 7.309 | 7.441 |

若每服每日不足 512 份，封存回执默认仍为单行，需按更多空间规划。分散到三服会增加分组与回执的固定开销。管理员还要留出未封存报告、更正的上一版、后台回收前的旧行、事务日志和维护余量。若套餐每月仅有 5 GB 数据库公开出口，日均 10 万大报告仅收件与汇总就约占 3.29 GB，网页查询、导出、重试和补传仍需余量。使用同一私网可减少跨云出口。默认日额度无法直接承载这一级别的流量。

每天 100 万份意味着平均每秒约 11.6 份。若集中在 10 分钟内到达，平均每秒约 1667 份，每分钟约 10 万个新来源可能超过单实例默认限流表。按上述大报告的分布，每天约 0.76 GB 压缩正文，全年仅回执约 24 GB。必须实测入口并发、持久化吞吐、聚合追赶时间、CPU、磁盘、连接和费用后再调整规模。

查询只读取日聚合。站点在内存保存最多 48 组查询，缓存最长 60 秒且不跨本服切日，汇总事务成功后清除本实例缓存。站点多实例共用 PostgreSQL 会话锁，同一时刻只有一个进程执行汇总。横向扩充 Web 实例不能消除写入同一游戏日预算的竞争，或让单库的汇总速度自动翻倍。

单个已连接的服务实例在 30 日模拟库上连续访问 27 个不同的游戏内摘要选项，只需一次同服批量查询，应用发出 1,150 字节、PG 返回 2,271 字节。18 次包含物种、野外、死亡、捕捉、孵化、时间范围与重复访问的统计查询，应用共发出 19,079 字节、PG 返回 567,934 字节。命中内存缓存时两者均为零。连接建立、切换连接、切日或查询条件变化会改变消耗。

365 日模拟库中有 43,800 份日报的汇总。在同机回环上测得 30 日孵化查询约 158 毫秒，全期孵化、捕捉、死亡分别约 1.81、1.80 和 1.67 秒。相同全期孵化与捕捉条件再次命中缓存约 8 至 14 毫秒。以上是本机单次观测，云端跨区网络、CPU 限额及公开并发请求会影响结果。

### 日常检查与历史归档

使用专用角色在 `psql` 查看不含单份内容的统计。Compose 中可以用 `docker compose exec -u postgres database psql -d kibo`。

```sql
SELECT pg_size_pretty(pg_database_size(current_database())) AS database_used;
SELECT relname, pg_size_pretty(pg_total_relation_size(relid)) AS table_and_indexes
FROM pg_statio_user_tables WHERE schemaname='kibo_special' ORDER BY pg_total_relation_size(relid) DESC;
SELECT game_day, reports, bytes, report_limit, byte_limit FROM kibo_special.budget ORDER BY game_day DESC LIMIT 30;
SELECT game_day, region, count(*) AS pending FROM kibo_special.snapshots
WHERE changed GROUP BY game_day, region ORDER BY game_day;
SELECT game_day, region, sum(cardinality(tokens)) AS compacted
FROM kibo_special.cold_receipts GROUP BY game_day, region ORDER BY game_day DESC LIMIT 30;
SELECT region, packed, count(*) AS days FROM kibo_special.rosters GROUP BY region, packed;
```

- 204 表示整批已持久化。汇总按服区、游戏日处理，通常每批 500 份并限制约 2 MiB 原始数据。野外、孵化、统计变更和队列确认处于同一事务。失败后保留待处理内容，从 5 秒开始翻倍退避，最长 300 秒。积压持续增长时检查 CPU、连接、存储、配额及流量，先扩容再提高相应阈值。
- 前一个完整游戏日保留当前汇总正文，便于同份修订。更正尚未入账时保留上次已入账的版本。再过一次区域换日后，已入账正文替换为随机 UUID、修订与绑定该 UUID 的 SHA-256 内容摘要。更早的历史补传在入账时直接转回执。休眠或故障会把这项清理推迟至恢复后。平台备份或日志需要单独设置保留期限。
- 回执用于防止迟到重试被重新计数。后台对同服同日达到 512 份的已封存回执分批压缩，每个事务最多 16384 份。按摘要的一个字节选桶，命中后仍对照完整 UUID、修订和内容摘要。冷桶不可变，新补报另计。上传先按日期获取共享锁，压缩尝试取得同日期独占锁，忙时跳过并稍后再试。聚合表、低样本私有合计、当日名录和预算随历史保留，使迟到的第 5 份仍可正确公开。
- 物种、原蛋和词条的历史分组单独压缩。每次旧日首次归档按服区、日期、来源及原蛋打包为原表行数组，保留所有计数、低样本组和未读状态。游戏内数字摘要用的日总行继续走独立索引。网页按需解包。真实的迟到报告只在同一事务中合并受影响的块，幂等重试不改历史聚合。`rosters.packed` 标记日表已归档，与回执分桶独立。
- 通常无需手动处理。若想在离线迁移前连同较小日期一起整理，先按下一节冻结全部实例，确保没有活跃汇总或写入，再用相同配置的原生服务执行一次 `kibo-daily --compact`。Compose 示例为 `docker compose run --rm --no-deps -e KIBO_READ_ONLY=0 app --compact`。该命令也会打包已过修订窗口且无待处理项的日表，仅连接数据库，不监听端口。锁繁忙时先排查仍在运行的写入实例。小批量数据未必值得单独分桶。PostgreSQL 回收死元组后通常会把空间留作复用，压缩完成不等于磁盘立即缩小。
- 不要删除 `snapshots`、`cold_receipts`、`budget` 等私有表来腾空间。这样会损坏去重、补传、限额或修订语义。磁盘不足时应提前迁移。

## 迁移与停写

使用同一版服务、完整的 `kibo_special` schema 和兼容的 [pg_dump](https://www.postgresql.org/docs/17/app-pgdump.html) 与 [pg_restore](https://www.postgresql.org/docs/17/app-pgrestore.html)。建议源、目标使用相同 PostgreSQL 大版本，客户端工具不能早于源库。Aiven 另见[官方逻辑迁移说明](https://aiven.io/docs/products/postgresql/howto/migrate-pg-dump-restore)。不依赖云主机的本地持久盘、数据库超级管理员、角色复制或服务商专用导出格式。

1. 迁移期间禁止新旧程序混写。如果此前在本机试用了尚无历史压缩表的版本，请先关闭旧服务，由相同角色用当前版本初始化新表和视图，再按下文冻结。新旧两端使用同一版核验脚本。目标创建空数据库和专用普通角色。暂时授权 `GRANT CONNECT, CREATE ON DATABASE defaultdb TO kibo_service;`，目标此刻不运行 Web 服务，也未创建 `kibo_special`。核对 `SELECT current_database(), current_user, to_regnamespace('kibo_special');`，最后一列应为 NULL。若迁入已由 Compose 初始化、专用 schema 已存在的空库，核实其中无业务表，下方恢复命令额外指定 `--schema=kibo_special --strict-names` 以只选择该 schema 内的对象。切勿向含其他真实业务数据的库强制恢复。
2. 先把所有旧实例切为 `KIBO_READ_ONLY=1` 并完成重启。确认旧版本实例已经退出、上传入口返回 503 且含 `Retry-After`、公开查询仍可读。也可完全停止 Web 服务并只保留数据库。客户端保留未确认项目。等现有事务结束，检查上文积压。尚未处理的修订也会完整迁移。若选择手动压缩，请在第一次核验之前完成。
3. 在可信管理机准备只有自己可读的工作目录，位于仓库外。设置连接用的 `PGHOST`、`PGPORT`、`PGDATABASE`、`PGUSER=kibo_service`、`PGSSLMODE=verify-full` 和 `PGSSLROOTCERT`。使用 `-W` 交互输入密码或受保护的凭据管理方式。以下命令从本项目 `services/kibo-daily` 目录起步，示例使用 Linux 终端。每条都应成功再继续。

```sh
umask 077
work="$(mktemp -d)"
psql -X -W -qAt -f deploy/verify.sql -o "$work/source.verify"
pg_dump -W --format=custom --schema=kibo_special --no-owner --no-acl \
  --file="$work/kibo-transfer.dump"
sha256sum "$work/kibo-transfer.dump"
```

4. 导出文件含匿名回执与尚未清理的汇总正文。仅在受信任主机上保管，跨机使用加密连接并重新核对 SHA-256。不要发送到聊天室、公开网盘或代码仓库。将管理终端的连接变量改为目标库对应的主机、端口、数据库和 CA。再次核对库名和角色，再以目标角色恢复。

```sh
pg_restore -W --dbname="$PGDATABASE" --single-transaction --exit-on-error \
  --no-owner --no-acl "$work/kibo-transfer.dump"
psql -X -W -v ON_ERROR_STOP=1 -c \
  'REVOKE ALL ON SCHEMA kibo_special FROM PUBLIC; REVOKE ALL ON ALL TABLES IN SCHEMA kibo_special FROM PUBLIC;'
psql -X -W -qAt -f deploy/verify.sql -o "$work/target.verify"
cmp "$work/source.verify" "$work/target.verify"
```

5. [verify.sql](deploy/verify.sql)只读取该 schema，在一致快照内比较各非空表的行数、与排列顺序无关的内容校验值，并按日期与服区列出总份数、待处理、已封存、当前正文、上次正文、异常数。最后的异常数应为零。脚本同时对照日预算与实际回执、孵化组合数。若出现 `!report-budget` 或 `!hatch-budget` 行，第三、四列分别是预算记录的数量和按表计算的数量，须先查清不一致的原因。核验结果不包含单份内容。若差异未解决，保持目标停写，排查版本、权限、源端是否还有写入等原因。
6. 用管理员收回临时的库级 `CREATE` 权限。以 `KIBO_READ_ONLY=1` 启动目标站，核实页面、历史日期、野外和孵蛋等统计与源端一致。核准代理、证书、时钟、上传地址及容量，切换域名或客户端入口。只将新端切为 `KIBO_READ_ONLY=0`，旧端继续停写。观察积压归零、后续正常日结入账及回执清理。目标开始收数后不能直接重新开放旧库。若必须再次迁移，先冻结最新写入端并以它为源。确认完成后按保留要求清除临时导出和核验文件。

## 上报协议

`POST /v2/daily` 使用 `Content-Type: application/json`。客户端以 `Content-Encoding: deflate` 发送一个带 zlib 头与校验的压缩流，也允许无编码的 JSON。压缩前和传输正文分别不超过 256 KiB。拒绝原始 DEFLATE、gzip、截断、校验错误、多个编码、尾随字节、重复对象键、浮点计数、未声明字段和 URL 参数。压缩包超过限额应减少本批天数，不得截断一天的内容。

### 单日报与补传

每天 04:00 按服务区切日。例如按日服时间，2026 年 12 月 27 日 04:00 可以接收 12 月 26 日 04:00 至次日 03:59:59 的汇总，也可补传更早、已经结束并有本机汇总的日期。自动路径不能提交 12 月 27 日的未完结数据。客户端按核实的游戏时间运行。服务器依据数据库 UTC 时钟及该服偏移判定，不接收玩家个人时区。未确认地区、时间或参与状态时不送出数据。

仅当玩家确认今天不再继续记录时，可以通过 `POST /v2/daily/early` 提前结算一次。只接受该服当前游戏日、单份 v2 报告、`Content-Encoding: deflate`。自动开关关闭时，明确请求的本次手动上传不会打开自动分享。客户端先固化本地快照，同一份重试不重复计入。数据库提交后才返回 HTTP 204 和 `X-Kibo-Receipt: stored`。同一编号换内容或改版返回 409，已提前结算的日子不接受覆盖。该接口不用于批量补传。

提前结算成功只表示入库，网站和插件社区摘要仍等到本服 04:00 后按门槛公开。服务会在换日时处理已提前结算的快照，重启也可恢复。只有收到确认的本机才显示上传结果，网站没有按玩家或回执号查询单份日报的入口。

每个服区、每个本地档案、每个游戏日生成独立的随机 128 位 `report`，写成 32 位小写十六进制，不得由账号、设备等稳定标识推导。服务端唯一键由服区、游戏日、随机编号组成。`revision` 是 1 至 2147483647 的整数。单日结构示例如下，测试日期与编号不要用于真实上报。

```json
{
  "v": 2,
  "region": "jp",
  "day": "2026-12-26",
  "report": "93a10e21ba8c40ae86456780b19fc32f",
  "revision": 1,
  "rows": [
    [0, 8, 1, 1],
    [500043, 7, 0, 12],
    [500043, 9, 2, 1],
    [500044, 9, 4, 1],
    [500043, 5, 2, 3, [0,0,0,1,1,0,0,0,0], [2,1,[[533821,1]]]],
    [500043, 6, 0, 1, [], [], [], [30004001,0]]
  ],
  "field": [30,12,12,2],
  "pairs": [[2,1,1,2]],
  "focus": [[500043,2,1,2,1,1],[500044,2,0,0,0,1]]
}
```

日常提交昨天尚未成功的结算。恢复分享或联网后，同一服区所有漏传历史合并发送，按日期从早到晚，允许缺日。跨服拆开，单批 2 至 60 个不同游戏日。超过日期或字节上限时分批，只剩一天时沿用单日结构。`days` 中的每项是省掉 `v`、`region` 的完整单日报。不同天的修订和随机编号彼此独立。

```json
{
  "v": 2,
  "region": "jp",
  "days": [
    {"day":"2026-11-30","report":"d72d69de5e9cf0b11a3f984b2558dc4a","revision":1,"rows":[]},
    {"day":"2026-12-02","report":"87372b8bf39f45b705a1b62f730dc46e","revision":2,"rows":[[500043,8,2,1]]}
  ]
}
```

同编号同修订同规范内容重复发送仍返回 204，改变行序、词条顺序或外层压缩不增加样本。上一个完整游戏日可用更高修订整份替换，包含减量、撤回与更正。更早日期只接收未见过的报告或完全一致的幂等重放。批次原子提交，任何一天失败整批回滚。成功后本机逐日持久记录回执，不再主动提交。超时后保留原编号与修订以免重复。

| 状态 | 处理 |
| --- | --- |
| 204 | 全部已持久化或相同重放，无正文。稍后由后台汇总公开 |
| 400 / 410 / 413 / 415 | 检查结构、协议版本、压缩和媒体类型。旧 `/v1` 接口已停用 |
| 409 | 旧修订、同修订冲突或历史已封存。先核实本地状态，必要时拆批定位冲突日 |
| 422 | 早于起始日或尚未结算。核对服务器时钟及服区，不得改填其他日期 |
| 429 | 来源限流或日额度。保留待传原件，遵守 `Retry-After`，必要时拆批避免影响其他日期 |
| 503、超时或断线 | 可能维护或尚未确认。按有上限的退避策略重试同一内容，避免持续占用带宽 |

### 每日报告的行

`rows` 可以为空，表示当日有合格记录但无匹配项。没有本机汇总的日期不能凭空补零。一天至多 4096 行、全部来源合计至多 100000 只。每行前四项依次为物种配置 ID、来源、游戏特殊类型、正整数只数。类型 0 至 5 依次为普通、异色、闪光、异色闪光、星彩、星彩闪光，互斥计数。

| 上报来源 | 类型 | 含义 |
| --- | --- | --- |
| 0 | 1 至 5 | 获得来源未核实 |
| 1 / 5 | 0 至 5 | 推定捕捉 / 回执确认捕捉 |
| 2 / 6 | 0 至 5 | 推定孵化 / 回执确认孵化 |
| 3 / 8 / 9 | 1 至 5 | 后续首次发现或未分批 / 当日首批 / 同点确证再刷新 |
| 4 | 1 至 5 | 其他已知获得，例如初始伙伴 |
| 7 | 0 至 5 | 在大世界实际目击死亡，不推定谁击败，不含副本 |

- 未取得回执时，日服项目对已有 `suppressLv` 正值推定捕捉、零推定孵化。缺失不能冒充已知。上报来源 3、8、9 包含客户端已同步的地图标记和后续新记录。真实物种缺失时仅这三种来源允许编号 0，计入全部物种的总量和类型，不列入物种榜。其他物种 ID 取 1 至 2147483647。
- 同一份报告用 `(物种, 来源, 类型, 蛋ID, 词缀掩码)` 唯一区分各行。没有第八项时末两项视为 `(0,-1)`。只有来源 1、2、5、6 能带第 5 至 7 项，只有 6 能带第 8 项。末尾没有资料的列可以省略，后面还有数据时空项用 `[]` 占位。
- 第 5 项为 F、E、D、C、B、A、S、SS、SSS 九档非负只数，总和不超过这行数量。资料缺失不能充当 F 档。
- 第 6 项仅用于类型 2、3、5 的彩色闪光因子，结构为 `[完整已读只数,带彩色只数,[[词条ID,携带只数],...]]`。客户端按游戏表实际读取的彩色档位上报，不计金色或银色。日服当前核实 24 个 ID，为 533801 至 533821、533823 至 533825。逐 ID 必须唯一、携带数为正，携带数合计等于带彩色只数，后者不超过已读数，已读数不超过该行只数。每只最多一个闪光因子。
- 第 7 项依次为皇冠、生命、攻击、防御、暴击率、破韧、超限七个数组。皇冠按原始 ID 1 至 6 排六档，六维按各自等级 1 至 9 排九档。每个数组只数总和不超过该行数量。未读项用空数组，六维仅计六项均已读的个体，六个数组总和必须相等。
- 第 8 项 `[eggId,mask]` 仅用于确实配到原蛋的确认孵化。按蛋种 ID 区分，当前日服目录有 94 种，同名不同 ID 不合并。`mask=-1` 表示词缀未读，0 表示已确认无词缀，1 至 4095 表示 12 个词缀按 `1 << (id - 1)` 合并的完整组合。缺第 8 项的确认孵化单独统计，不能混入逐蛋分母。
- 服务器按数字 ID 接收新版物种、原蛋和已确认的彩色因子，范围 1 至 2147483647。不收玩家提供的名称、说明或图片。补齐目录后按同一 ID 显示名称，无需客户端重报。超出分组预算时整批返回 429，服务端不会在确认后丢弃额外物种的明细。验证类型、数量及样本数能限制无效输入，但不能验证匿名报告是否忠实记录了游戏行为。

### 大世界研究

`field` 仅随有效首扫报告上报，顺序为 `[完整观察分钟,首扫后目击死亡数,首次确证再刷新前目击死亡数,至少一次死亡后确证的再刷新只数]`。分钟范围 0 至 1440。首扫后死亡不超过来源 7 的日合计。没有确证再刷新时第三项为 −1。若第一次再刷新前已发生死亡，后续累计覆盖全部来源 9。没有死亡时第四项为 0。

`pairs` 只在有 `field` 时提供。每行 `[前窗死亡档,完整对数,后窗有再刷的对数,后窗再刷总只数]`。每对是连续不重叠的前 15 分钟和后 15 分钟，中断不拼接。死亡档 0 至 5 依次为 0、1 至 9、10 至 49、50 至 99、100 至 299、300 及以上。每档一行，合计对数乘 30 不超过观察分钟，最低死亡量不超过首扫后死亡总数，后窗合计不超过当天来源 9。后窗有再刷对数与只数需同时为 0 或同时为正。

`focus` 仅在有 `pairs` 时提供。只保留前窗死亡至少 10 只、单一物种严格过半的完整对。每行 `[species,band,pairs,following,same,seen]`，每个物种和档位组合唯一。`pairs` 是以本物种为主的对数，`following` 为这些对的后窗已识别物种的再刷只数，`same` 是其中该物种只数。`seen` 是本档全部定向对后窗中该物种的再刷只数。只在后窗出现的物种相应的 `pairs`、`following`、`same` 为零。按档校验 `sum(seen)=sum(following)`。同物种跨档的 `seen` 不得超过来源 9 的已识别数量。未知物种计入总体再刷，不计入定向对照。协议不接收坐标、轨迹或时间戳。

### 观察、捕捉和孵化时段

先升级服务再启用新版客户端。两项可选字段均放在单份日报内，沿用同一份压缩、回执、修订和去重规则。旧服务会拒绝陌生字段。旧日报无需更改，缺记录的时段不会补作零。

- `hours` 最多 4096 行，每行为 `[物种,来源,类型,蛋种,词缀,地图,小时,时间依据,只数]`。前五项与 `rows` 的同组完全一致，未配对用蛋种 0、词缀 −1。相同前八项只传一行，时段之和不能超过该组原有只数。仅接收特殊初见（8 首批、3 后续）、确认再刷 9、确认捕捉特殊 5 及确认孵化 6（含普通）。旧推定孵化 2 不进时段。
- 小时取游戏服务器当地的 0 至 23，页面按同一游戏日从 04 点排到次日 03 点。时间依据 0 是有游戏事件时间，1 是首次观测、捕捉回执或领取时间，2 只允许孵化推算。三组分开展示。地图只允许公开大世界场景配置编号 100、101、200 或未知 0，孵化必须用 0。不上传坐标、秒级事件时间、个人世界或个体标识。
- `watch` 最多 512 行，每行为 `[地图,小时,观察秒数]`。前两项不重复，秒数为正，同一小时所有地图合计不超过 3600 秒。

## 查询与口径

`GET /` 返回 C++ 渲染的中文页面。`GET /v2/stats` 返回相同查询的汇总 JSON，例如 `/v2/stats?region=jp&source=-5&egg=30004001&affix=0&species=500043&period=7`。地区限 `jp`、`cn`、`global`，一次只看一个服区。`species=0` 代表全部物种。`day` 为截止游戏日，省略时取该服最新已完结日期。`lastClosedDay` 始终返回该服最新完结日。`period` 取 1、7、30 或 0，依次为所选日、截至该日最近 7 个或 30 个自然日、截至该日的全部历史。`days` 最多给出过去 30 个自然日中可公开的样本，不把缺日当零。`total` 和各列表按所选周期累计。

网页、CSS 和完整统计 JSON 支持 gzip。CSS 地址 `/assets/kibo.css?v=版本值` 随内容变化，版本匹配时可缓存一年。普通页面和完整统计支持 ETag 协商与最长 60 秒公开缓存，含检索词的页面不允许保存。服务在响应时限制数据缓存不超过该服下一次换日。

游戏内数字接口使用 `GET /v2/summary?region=jp&period=7&source=3`。三个参数都必填且不能额外增加参数。周期仅支持 1、7 和 30，来源可选 3、8、9、11、10、−2、−5、−6、−7。只返回最新完结日及所选周期的公开汇总，无图片、物种表或逐日明细。以下示例为虚构数据。

```json
{"v":1,"region":"jp","through":"2026-12-26","period":7,"source":3,"reports":840,"active":396,"published":true,"counts":[0,230,182,123,58,32]}
```

`v` 为数字摘要结构版本。截止日 `through` 使用数据库对服区换日的计算。公开条件按日检查，`reports` 统计已公开的日报份数，`active` 统计其中有该项记录的份数。`counts` 按类型 0 至 5 排列，仅特殊来源的第 0 项始终为 0。`published=false` 时不要把占位零值当作真实统计。服务按服区一次查询全部 27 种组合，独立缓存最多 5 分钟。新报告上账后，游戏内摘要可能比网页晚几分钟更新。

| 查询来源 `source` | 统计组 |
| --- | --- |
| 3，默认 | 野外特殊遇见，合并上报来源 3、8、9 |
| 8 / 9 / 11 | 特殊首批 / 确证再刷新 / 后续初见或未分批 |
| 7 / 10 | 目击特殊死亡 / 目击普通及特殊死亡 |
| −1 | 全部特殊获得，合并 0、1、2、4、5、6，排除遇见和目击死亡 |
| −2 / −3 | 特殊捕捉合计 1+5 / 特殊孵化合计 2+6 |
| 0 / 1 / 2 / 4 / 5 / 6 | 对应原始来源，仅特殊获得 |
| −4 | 已捕捉普通的独立资质面板，合并 1、5 |
| −5 | 来源 6 且确实配到原蛋，含普通及特殊孵化 |
| −6 / −7 | 来源 6 未配原蛋 / 来源 2 推定孵化，分别含普通及特殊 |

- `source=-5` 支持 `egg=0` 全部已配蛋或指定原始蛋 ID，`affix=-2` 全部掩码、−1 未读、0 无词缀、1 至 4095 精确组合。`eggs` 列表保留物种和词缀过滤，`affixes` 列表保留物种和蛋种过滤，`species` 列表保留蛋种和词缀过滤。每个列表只放开自身维度。只要没配到原蛋，即使已经确认孵化也不会进入按蛋分母。
- 仅页面支持 `q` 查物种，已配蛋页另有 `e` 查蛋种或候选物种。每个检索词最多 80 个 UTF-8 字节。`page` 可取 1 至 9999。`rank=-3` 按有记录人日，−1 按总只数，1 至 5 按类型。含普通的孵化与全部死亡组可选 −2 汇总特殊、0 单看普通，其他页面这两值回到 −1。普通捕捉页无数量排行。`apt=0` 看选择范围，1 至 5 切换单类特殊。捕捉页须指定物种，孵化页还可用 6 看普通。搜索和展示选项不进入数据库查询。
- `reports` 为可公开日期的全部匿名报告人日，含当日无此类记录和只有普通捕捉的报告。`active` 为有匹配记录的人日，`special` 为有匹配特殊记录的人日。先在一份报告内合并各来源与物种再去重。`frequency` 的六档对应 0、1、2、3、4、5 只及以上。0 档为 `reports-active`，不能据此断言未刷新。`tail` 将最后一档展开为 5 至 9、10 至 14、15 至 19、20 至 29、30 至 49、50 至 99、100 及以上。不能把两组重复相加。
- `counts` 和 `shares` 按互斥类型统计只数和条件占比，`players` 按每类有记录人日统计，后者可以重叠。特殊页面仅以类型 1 至 5 为分母。仅 −5、−6、−7 和 10 含普通。分母为零时比例为 `null`。普通捕捉 −4 只返回资质图表与公开状态，不返回普通总量、活动人日、频数或特殊概况。
- `grades`、`crowns`、`axes` 分别按该项已读样本计算。特殊捕捉指定物种及孵化页面支持 `byKind`，顺序为 1 至 5。孵化另有 `ordinary`。`rainbow` 仅捕捉和孵化面板提供，区分 2、3、5，`read` 是完整已读数量，`colored` 是其中带彩色数量，`carries` 给出 24 个词条。未读和已读无彩色分别显示。
- `observed`、`caught`、`defeated` 对应野外遇见、特殊捕捉合计和目击特殊死亡。`field` 是同服同时间的全物种研究，独立于物种筛选，普通资质和孵化页不带该字段。`durations` 的观察时长档为 0 至 14、15 至 59、60 至 179、180 分钟及以上，`deaths` 按前述六个死亡档，`grid` 为两者交叉。`pairs` 把多次配对和独立日报份数分开。`focus` 在同死亡档内比较以该物种为主和其他物种为主的两组后窗。`otherFollowing` 排除该物种主导的前窗，`otherSame` 来自 `seen-same`。一份日报可为两侧各贡献一次支持，不能将两侧报告数相加当成独立样本数。
- 每服每日各组单独检查至少 5 份的门槛。样本不足时不公开该天该组。达到总报告门槛但某来源确实无人记录时，全部物种组可显示零参与。指定物种只纳入该物种及来源达到门槛的日期，保留选择。各组可公开日期可能不同，不能根据差额推断隐藏内容。物种列表最多 512 种，优先游戏目录与当前选择。定向对照须同日同档两侧各有至少 5 份独立日报，最多 2048 个物种与档位组合。
- 面板以读到对应资料的独立日报数检查门槛。周期内某可公开日存在 1 至 4 份读数时，相应的 `maskedGrades`、`maskedCrowns` 或 `maskedAxes` 为真，各组使用占位值。彩色词条逐日逐格保护，用 −1 表示隐藏，上级样本不足也隐藏子项，只有一个词条被隐藏时再屏蔽另一项以减少相减推断。被隐藏数值不参与求和、占比或“零出现”判断。

查询有时间分组的来源时，`/v2/stats` 返回 `hours`。每项给出 `world`（−1 全地图）、`hour`、`basis`、`count`、`reports` 与六种类型的 `types`。每服每天按当前来源、物种、原蛋、词缀、地图、小时和时间依据分组，独立达标后再汇总。类型下的少量正样本以 −1 标记。汇总、单图、各类型的有效日可能不同。

确认再刷 `source=9` 另有 `watch`，含观察 `seconds` 与 `reports`。每百观察小时的再刷数用 `360000 × matched / matchedSeconds`，只纳入同一日报、同一地图、同一小时有观察覆盖的记录。观察日报达标后，若配对再刷有记录但未达门槛，该组当日的分子与分母同时排除。网页对不足一小时的累计观察不折算。这个指标用于比较观测强度，不能视为游戏的真实刷新率。

## 隐私和解释限制

上传内容不含账号、UID、昵称、个体 GUID、设备信息、本机路径、地图坐标、事件时间或逐只明细。应用不把 IP、User-Agent、正文和随机日报编号写入访问日志，不提供查询单份报告的接口。网络与托管层仍会收到连接信息，配置第三方代理、数据库、图片 CDN 和日志时需核对各自隐私设置。应限制数据库对外权限、避免记录绑定参数和未脱敏错误内容。

匿名报告无法证明独立真实玩家身份。参与者选择、客户端同步范围、观察时长、漏报、重复观察和未知资料都可能造成偏差。条件构成、观察到的频率或定向窗口差异不能用来宣称官方刷新概率、因果关系、击败归属或捕捉转化率。小样本保护和限流也无法消灭恶意伪报或差分推断。

## 经授权后提供图片

先核对图片的使用和分发范围。可以把获准公开的图片放在独立静态站点或 CDN 上，路径形如 `https://images.example.org/art/500185.webp`，同时设 `KIBO_ART_ORIGIN=https://images.example.org`。图片源需自行核对清单、启用缓存及适用的响应压缩。网页、上报与动态查询仍由此服务提供，静态文件托管本身不能接收 POST、执行 C++ 或安全保管数据库密码。

也可以在 Compose 主机上准备只含获准文件的独立目录，确保容器内 UID 65532 可读。下例将该目录只读挂载为本站 `/art/`，请勿同时配置外部图片源。

```sh
export KIBO_PUBLIC_ART=/srv/kibo/approved-art
docker compose -f compose.yaml -f compose.art.yaml --profile https up -d --build
```

服务启动时只登记普通非空图片文件，扩展名限 `.webp`、`.png`、`.jpg`、`.svg`，不接受上传。目录中所有符合条件的图片均能按路径访问。若无外部图片源且未找到完整的头像、属性和背景清单，页面自动使用无图布局。修改图片后重启应用更新清单。

## 仅本机开发

需要完整本机预览时，准备本地的 `web/art/`，使用独立 Compose 项目。以下命令不启用公网入口，应用端口仅映射到 `127.0.0.1`。访问 `http://127.0.0.1:10000/` 查看，结束后停止同一项目。不要用该覆盖配置部署公网服务。

```sh
export KIBO_DOMAIN=localhost
docker compose -p kibo-preview -f compose.yaml -f compose.preview.yaml up -d --build app
docker compose -p kibo-preview -f compose.yaml -f compose.preview.yaml down
```

从本目录执行 `docker build -t kibo-daily .`。连接专门的 TLS 测试数据库，在本机环境中提供测试用 `DATABASE_URL` 和受信任 CA。以下为使用本地 CA 的示例，数据库地址必须能从容器内到达，证书 SAN 要匹配连接主机名。

```sh
docker run --rm -p 127.0.0.1:10000:10000 \
  -e DATABASE_URL -e PGSSLROOTCERT=/run/ca.crt \
  -v "$PWD/local-test-ca.crt:/run/ca.crt:ro" kibo-daily
```

镜像使用 Debian trixie、libpq、zlib、libcurl、libpng、libwebp、cpp-httplib 和 nlohmann/json。后两项在构建时下载固定版本、校验 SHA-256，许可随镜像保存。源码构建与运行阶段均不要求玩家密钥。不要将 `.env`、数据库数据目录、私钥、临时证书或测试报告放入仓库。

## 隔离演示数据

单卷镜像支持用同一个域名预览虚构日报，平常保持 `KIBO_DEMO=off`。将
`KIBO_DEMO_FIRST_DAY` 和 `KIBO_DEMO_THROUGH` 设为首尾两个已结算的演示日。
部署 `load` 模式，仅对准确路径 `/v2/daily?demo=1` 接受 deflate 压缩包，
且压缩字节的 SHA-256 必须与 `KIBO_DEMO_DIGESTS` 中的一个值一致（逗号分隔的小写十六进制）。
导入前先核对 `/v2/stats?demo=1` 的 `demo` 标志为真，禁止将样例发送到正式上报地址。
演示和正式统计的数据库、查询缓存均分开。游戏插件只读正式摘要。

核对汇总后清空摘要白名单，部署 `show` 模式，关闭样例写入并在网站显示带标记的演示入口。
结束演示时用 `KIBO_DEMO=remove` 部署一次，再恢复 `off`。清理仅针对名称固定为
`kibo_demo` 且有初始化标记的数据库。网站没有删除操作入口。
