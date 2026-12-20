# 构建、验证与工具规则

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
PowerShell 找不到 `cmake` 时，读取现有 `.build/windows-vs2022/CMakeCache.txt` 的 `CMAKE_COMMAND:INTERNAL` 并验证该可执行文件存在，用其绝对路径执行相同命令，不另建构建树。整包安装后，逐插件比较 `package/<插件名>/` 与 `game-package/Cabbird/plugins/<插件名>/` 的运行文件和包资源哈希；`.pdb/.lib/.exp` 属于开发产物，不要求出现在运行包中。保留常用目录的用户配置、数据与宿主 `.cache`，不能把其额外文件当成待删除的包差异。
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

保留初始工作区改动，使用 `git status --short --branch`、`git diff --check`、`git diff --staged`。
只有用户或明确任务流程要求时提交，使用 Conventional Commit；仅暂存明确路径，禁止 `git add -A`，
禁止提交 `.local/`、`.temp/`、`.build/`、日志、dump 或其他任务的文件。

整合上游后，发布前必须执行 `git fetch upstream main` 与 `git fetch origin main`，随后运行
`git merge-base --is-ancestor upstream/main origin/main`（退出码须为 0）和
`git rev-list --left-right --count upstream/main...origin/main`（第一列须为 0）。仅 `git push`
成功无法证明上游已合入；失败时继续处理合并，不创建本次整合的 Release tag。UI ABI 有差异时，
保留上游公开前缀、本地扩展追加在后，宿主与所有插件需一并重建及安装，常用包不得混用旧布局的产物。

### 外观显示偏好离线导入

关闭游戏和启动器后，运行 `python tools/import_dorm_settings.py .build/windows-vs2022/game-package/Cabbird` 预检。仅在安装五合一插件且清除旧插件包之后加 `--apply`。四个旧身份的 schemaVersion 2 显示偏好分别导入新配置目录，保留原文件，不覆盖已有配置。无旧文件时无需操作。不迁移账号拥有记录，不处理热重载。

导入命令按 manifest ID 清点五种外观包，不按文件夹名判断。缺少 1.3.0 或有效入口文件、存在同 ID 副本或任何旧外观包并存时返回非零；--apply 在写入前拒绝这些状态。不会自动卸载旧包。

预检独立于包清单查找四个旧配置域：即便原插件已卸载，也检查其显示偏好。四个组件的配置 ID 保持不变，在合成身份下读取对应文件。主身份已有配置不处理；未安装指定版本时报错退出，不能据此认为源配置丢失。

验收包数量按全新临时目录安装的 GameRuntime/plugins 实际目录清点，再逐个执行包校验和描述符握手；不把关闭的可选目标或构建目录中遗留 DLL 计入。入口文件存在性检查不能代替握手。
