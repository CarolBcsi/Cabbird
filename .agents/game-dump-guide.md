# 日服游戏更新后的 metadata dump 指引

## 2026-12-28 蓝源日报与特殊奇波标记合并

复用原生 SpecialMonsterHudManager、MapStore 及 #352 大地图图标与现有 Profile 布局，不增加游戏偏移或新扫描来源。当前 JP 35107086 的 dump.cs 第 189053、223205 行核实 HUD 管理器和目标字典，675332 为世界特殊奇波列表。执行 `python -B .temp/map352_jp.py` 核实日服 world_filter_mark 的 9901–9905、9913、world_area 及地图接口。三个客户端的日报各自保留原 client 值，同时读取同一份原标记布局。JP 合同和离线宿主核对不能替代各服实机验收。

## 2026-12-28 图鉴自动补齐 #372

同一日服 dump 第 266967、266983、267021、267024 行确认生命条数量及总量与单条上限，267289、267292 行确认保护与解除入口。第 1127933 行确认按页面名称关闭接口。复用 RouteCapture 的原生读取和保护，并沿用 KiboSkillAuto Profile 及确认捕捉事务。15% 是 #372 的策略阈值，不代表游戏保证可捕捉。只关闭识别出的结果页。客户端、实体与回执仍待用户实测。

跨图沿用 RouteCapture/native_transfer.hpp 原生入口，核对同一日服 dump 第 962319、1037214 行，结合当前场景 ID、场景加载、角色控制状态与代理就绪共同判断到达。仅下发请求不能作为切图成功。插件在 Game 回调分次推进，抵达后等待连续 10 秒就绪再重扫，不在回调内阻塞。

#372 的 706e3b51 将附近可识别范围扩展到现有点表的全部 171 种。原生实现继续用来源分类排除手动与纯孵化目标，导航前另查能否按点位前往，允许寻路的物种集合维持原来的 139 种。到点后 3 秒释放位移保持，8 秒检查附近，这是等待策略，不能当成服务器刷新时间。

## 2026-12-28 探索工具地图编号读取

- 配对的 .temp/ap-metadata-output/current-jp-35107086-2026-12-17/dump.cs 第 1041134 行为按地图和类型读取编号的 GetObjectsIdByType(int, EWorldObjectType)，返回 List<int>。第 1916239–1916244 行核对 List<T>、_items 与 _size。这里只确认名称和类型，不使用 dump 的字段地址。
- 复用 AutoLoot 的整数列表读取方式，ExplorationTools 只在 Game 回调按运行时元数据验证字段、活动长度和数组容量。数据起点来自 SDK ArrayElementBase，不引入固定偏移。没有该接口或字段时仍用原生枚举，读数越界拒绝发布。地图切换清理索引，不能复用物品状态。离线夹具不能替代游戏实测。

## 2026-12-28 蓝源日报取证

日服 current-jp-35107086-2026-12-17/dump.cs 的 TDGacha.get_gachaName / get_timelimit 约 979916 / 979925 行。后者是时间表键，经 CommonTimeManager.TryGetCommonTime（约 686403 行）求开放范围。抽取时刻取 GachaHistoryItem.get_gachaTime（约 2234316 行）。新卡池按真实编号及名称分开，未读到起止不得用观察首末冒充开放期。孵化参考 690421–434、691607、691700、693709、2239278、2239347、2246747、2247021、2262203、2262496 的队列、CSProductsOps、SCProductFinish 和 CSBatchHatchOut / SCBatchHatchOutRsp，区分预计完成和实际领取。

JP/tables/products.json 的 502001–3 产出 1810001–3。common_item.json 的 useFunction 对应 drop.json 的 930001–3，灵子类型 9，星级核对 soulessence.json。各有 36 个候选，不能按候选数量算概率。ReqUseItem / ReqBatchUseItem 回调约 1060322/5 行，CSUseItem / SCUseItem / CSBatchUseItem 约 2224366/2224435/2224474 行。SCUseItem 只有状态码，只有同一请求可关联 Rewards 和实际等量灵子才计。CSComposeSoulEssence 约 2223304 行对应升级，不作为拆封。是否存在可用实际奖励回调由玩家实测验证。

奇波日报日服 35107086 复核见 .temp/dec27/share-client/verify_jp.py。dump.cs 第 202056 行 EnemyUnit.OnEntityDead，第 264517 行 AliveData.get_aliveState，第 323926 行 WorldEntityData.get_worldId，第 332410 行 EntityManager.IsEntityDead。第 264872 行 SetAliveState 虽有声明，1.3.3 已撤掉该回调。家园工坊 ReqProductFinishByPGuidList 对应 SCProductFinish，不能靠安排蛋推定孵化成功，另核第 2246747 行 BatchHatchResult 的蛋与个体配对，仍需用户验证实际领取路径。

## 2026-12-27 组合插件与 PR 复核

沿用下节配对的 JP 35107086 输入。以下行号对应 `.temp/ap-metadata-output/current-jp-35107086-2026-12-17/dump.cs`，表名对应 `D:/AzurPro/AzurPromiliaData/JP/tables/`。未重新提取或操作游戏进程。

- 奇波小屋和日报。PetData 681564–681817、PetSpecialType 2265847–64（0..5 六种，6 未定义）、PetStationedWorkStatusType 2247435–54。用 `.temp/dec27/grade/lookup.py code 682110` 核实 GetPetGradeNew(ulong) 调用 TDPet.get_petStage、get_petrare、CalculatePetGradeRank(totalScore, petRank, petRare)，Item1/Item2 对应原评分与档位。pet_learningenum 生命 5、攻击 1、防御 3、暴击率 7、破韧 230、超限 229，pet_learningtalent 54 行，pet_feature 7 特质。只读个体 PetData.feature，模板列已废弃。pet_hobby 不作性格依据。
- 日报皇冠按 pet_talent.filterContentId 与 system_filtercontent 的 ja-JP 配对文本核对。底层 1、2 共用 20 / crown01 且没有 pixelIcon，3 至 6 依次 21 至 24 / crown02 至 crown05。玩家看到的五档依次为天赋平平、略有才能、充满潜力、天资出众、天赋异禀。按原六档保存计数，展示前合并前两档。FlymsgPetCatalog.GetPetTalentByGrade 550502 与 SetCrownIcon 550427，原始六维 initLevel 逐项读，不能把培养后的 level 当初始。pet_learningtalent 的六项各有 F、E、D、C、B、A、S、SS、SSS 九档。
- 日报彩色词条。配对 JP 35107086 的 PetData.special（681592）2 / 3 / 5 与 HasFlashGene（681734）一致。读取 PetData.geneInfos（681617）、CNewGeneInfo.geneId（681551）和 TDPetDna.get_rarity（998886）。pet_dna.json 的 rarity 6 共 24 条，533801～533821 及 533823～533825，不含 533822。与 home_talent 的劳动天赋等级、资质和彩冠分开。introduction.json 的 texts.ja-JP 键 215611653227520 说明最多 8 个因子、最多 1 个闪光因子、同因子不能重复且因子果不能替换闪光因子。重复同 ID 不多算，冲突多 ID 不进已读。pet.specialDna 是物种的候选，259 条中 40 条空，219 条各有 5 或 6 个候选。小浮蝶、浮蝶、幻蝶、森彩灵蝶对应 500043、500044、500045、500185，候选相同也需分别统计。不能用候选或表内权重冒充样本概率。
- 地图遇见须与 SpecialKiboMarkers 和 RarityScan 的数据源交叉核实。JP MapStore.get_specialMonsters 675332 返回 WorldSpecialMonster 列表，675368 有过期判断，mapId / objId / specialType / expireTime / index / isRandomMonster / groupId / petId 在 2281942–2282062。UpsertSpecialMonsterFromMail 675356 可缺 petId。MapManager.GetAllSpecialPetNode 1121017、AppendRuntimeSpecialPetNodesByType 1121026 还需核实服务缓存。SpecialMonsterHudManager.TryBindEntity 223295、WorldEntityData.get_worldMapId 323911 可核对位置关联。只使用已同步记录，不主动请求刷新。登录初次、同地点新轮次、持续标记、切区、历史快照重放、未给物种逐项验证，缺证据不猜。
- 三入口对照。AzurWorld.get_service 188086 → SceneService.map → MapService.get_IsScenePrepared 1040984。GetServerData 1041020、GetRemoteServerData 1041215 读取现有缓存。GetObjectsIdByType 1041131 依次查 FixedEnemies、RandomEnemies、ChestEnemies。ObjectServerData 1041405–1041420 确认场景、对象、active/complete 和 _syncData。EnemyGroupSync 1041840、1041856、1041864 用可见槽位核对 SpecialIndex，随机组 1041928 的 RandomResults 必须得到唯一实际组。固定组按 TDWorldmapTable.GetData 965304 与 get_expandId 965110。TDWorldEnemyGroup.GetEnemyList 963606、TDEnemyPack.get_enemyId 977257、TDEnemy.GetBasePetId 944503。3160 组共 11650 个引用都能对应 enemy_pack 行，仍须检查 enemy 行；310369 和 311145 经 pet_customized 还原成 500297 和 500134。MonsterData.get_BelongGroup 305764 与 EnemyGroupUnit.get_ObjID 201430 优先，单体再看 worldMapId。点位活动和按服务器时间已结束后出现的新有效期用于区分轮次。补入同一轮的来源、推迟到期和短时不可见不各算一次；两次读取间同一位置同类型无明确新证据的刷新仍可能遗漏。
- 野外观察只消费当前已加载的游戏列表。配对 dump 的 AzurWorld.get_proxyCenter 188078、ProxyManager.get_worldStarted 1037189、get_curWorldId 1037183、EntityManager.GetAllMonsters 332829、EntityHandle.IsValid 339120、get_entity 339113、Entity.data 230645、AliveData.UUID 264370、MonsterData.get_IsWorldMonster 305757、get_config 305568、TDEnemy.get_petId 944593、get_SpecialTypeParam 305795。EMonsterSpecialType 244094–109 与 PetSpecialType 2265847–64 的 0..5 同义，6 不计入。EnemyUnit.OnEntityDead 202056 核对 handle 与实体，AliveData.get_aliveState 264517 和 EEntityAliveState.Dead 242168 用于确认观察到死亡。消失、濒死、放生均不证明被击败，更不能断言由本人击败。捕捉后的等级、皇冠和六维须核对 PetData、pet_talent 与 pet_learningenum。地图未入仓的个体不补资质或词条。
- JP 野外筛选要同时查 ProxyManager.get_curWorldType 1037186、EWorldType 1036406、TDExploreMapGroupTable.GetGroupsByMapId 944818。world_city 的 266–269 是 type=1 的副本，不能只看 World，isBigWorld 也不对应日常地图。explore_map_group 两条与 world_difficulty_city 十三条都只指向 100、101。代码仅信运行时探索表，不写死场景号。MapStore.get_specialMonsters 675332、SyncMarkInfosSpecial 675353、UpsertSpecialMonsterFromMail 675356、IsSpecialMonsterExpired 675368、MapService.m_RemoteServerDataCache 1040970、GetRemoteServerData 1041215、GetCachedRemoteDynamicObjectsIdByType 1041224 只查已同步资料。固定与随机组取 SpecialIndex、VisibleEnemies 和实际随机结果，经 world_enemy_group → enemy_pack → TDEnemy.GetBasePetId 定物种。离线核对 .temp/dec27/map-read/verify_jp.py 和 test.cmd，50 类型、120 项签名、3160 组 11650 个槽位，不能代替在线客户端可见性验收。
- JP 35107086 的 pet.json 有 259 条。按 name 文本键查 texts.ja-JP，在这份实物中，258 个已知简中名称与 KiboRelease/assets/names.json 逐字相同；剩余 500639 的键 2150228132102400 对应「薄金鬼」。这补充了旧版本缺名记录。网页按数值 ID 关联，重名宠物不合并。不能通过旧图库或图鉴号推断新的名称和图标。
- 邮件同步的特殊地图点只给类型、没有物种时，只计入遇见来源的特殊类型。按同服、场景、点、特殊类型及轮次补齐物种，替换占位。用 .temp/dec27/map-read/verify_jp.py 核对 MapStore、可见敌群、同步和附近合约。
- 孵化核实。JP pet_egg 94 项且存在同名异号，egg_affix 12 项。5 为闪光概率提升，6 为必定闪光，8 为必定星彩。50001001–50001003 明确不能闪光，40003007–40003012 与 50003001 的六次保证针对物种。基础 petProb 相同不能代表实际概率相同。按 pet_egg.desc、specialDesc、词缀和确切物种映射定说明。PetEggData 681895–904 取 guid/configId 和 affixList，GetEggData 682158。词缀未读不能按无词缀处理。BatchHatchResult 2246788/2246803 原蛋与奇波直接对应，triggeredAffixIds 是触发结果。SCHatchFinish 2242563、SCHatchOutPetEggRsp 2262514 只有结果，不能单独确定原蛋。CSHatchOperator 2242424 原蛋，CSHatchOutPetEgg 2262473 的池编号要与 IncubationPoolInfo 2262231/2262246 匹配。游戏内 NetMessage 121104、121116 对一次性回调用相同 GetMessageKey(msgId,seqNo)，仅限已解析的孵化事件，相关标识不进入网站。配对声明与本机静态调用不能证明游戏实时覆盖。
- 日报分类限制。查 `.temp/dec27/grade/lookup.py code 681662 2261939`，SyncNormalPetInfo 将 get_suppressLv 值写到 PetData.catchLevel（681605），2261191 存储可空，零不能独立证明孵化。既有正值和零分别标推定捕获、推定孵化，缺失值单列，普通与特殊都须覆盖。不要用 RouteCapture 的野外实体 UUID 代替入仓 GUID。SCHatchFinish.get_petGuid（2242563）、BatchHatchResult（2246788、2246803）、SCHatchOutPetEggRsp（2262514）有声明，未验证完整收件路径。日报只反映本地观察到的新增记录。

- 装备助手离屏核对（12 月 27 日）。从插件 assets/equip-costs.json 提取 accessory.cost 与 craft.m 的物品编号，按 JP/tables/common_item.json 的 rows[].id → name → texts["ja-JP"] 查名。当前 22 项均有对应文本，313001 粗糙皮革、353000 风铜锭、313013 月麻布、1600031 普通的灵粹、1600032 凝聚的灵粹，不能按变量里历史英文 shard、fiber 猜材料种类。currency.json 的 2 为尤尼，700～708 为地、水、火、风、冰、雷、木、光、暗元素微粒。更新装备配方或日服表时要复核消耗预览、保留量、拦截原因三处，不据此宣称实际交易成功。

- #365 外观五合一。核对 `get_bones`（2556942）、`set_sharedMesh`（2556951）、`GetIndexCount`（2558591）和 `SetTriangles(int[], int)`（2558604）。`hero_clothing` 的 104045 对应 clothingId 1040011、hero 104001。骨骼名 ClothBow、ClothFlower 来自 PR，离线验证涵盖分组与复位。日服实际网格、切换场景与显示效果需游戏内确认。
- #348 奇波放生与家园。执行 `python -B .temp/dec27/kibo/jp_contract.py` 对照 11 个类型、35 个成员以及蛋形态、颜色、资质与天赋表。500639 没有离线名称的情况仍走游戏内名称，不能补猜。运行时能否确认放生、切换账号、锁定与家园保护须另验。
- #353 星结卡。按 `common_item.type == 410` 核出 1000001～1000009、1000091 共十种，与允许清单的位次、简繁译名核对。读包内库存沿用 `BagManager.getItemNumByItemId`，当前编队从 `FormationManager.GetAllPosData` 读取 `pet_guid`。
- #320 同名蛋。由 `pet_egg.worldItemId` 关联 `world_spawner.id`、`world_reborn_action.actionList` 第二列及 `world_reborn_pos.worldDiffRule` 第二列，30102001～30102009 仅对应 sceneId 100，30202001～30202009 仅对应 101。`world_area` 的 100000、101000 分别为新芽山谷、弗利斯城邦。30101001、30101002 按蛋描述区分普通与栗栗花。表文本要在本表 `texts["ja-JP"]` 按键取，不能从客户端区域名推测文本语言。
- #352 用 `python -B .temp/map352_jp.py` 重核地图节点、变换与点击合同，以及世界地图标记 9901～9905 和 9913 共用的原生图标。缩放边界在离线夹具验证，游戏投影由用户验收。

### 角色定弦 1.4.0

同一份 JP dump 的 `HeroData` 存在两个字段。`heroGrade`（1066886）进入大世界 `SetStar`（307925），`heroStar`（1066885）独立保留。配对本机程序的离线调用链显示 `HeroEntity.OnHeroGradeChange`（308071）末尾有 `BuffService.ReqHeroGradeElement`，不能照搬整段。`AliveElementSystem.InitHeroGradeElement`（278621）读取 `Macro.IsBattleSimulator`（252304），普通大世界不能依赖该方法。`ETransmitType.SetHeroGrade`（245110）在 `AliveSkillSystem`（291440）触发 `ReplaceHeroGradeSkill`（291378）和被动刷新。`UnlockLoadSkill`（291381）的预载回调（291272）可以晚于事件才写槽位。回读实际槽位，撤销时保留原有实例。不要广播初始化事件或清除整类效果。

`TDHeroGradeTable.GetDataByHero(int)`（947491）、`TDHeroGrade`（987148）和 `TDHeroGradeEffect`（987223）分别对应 hero_grade、hero_grade_effect。两表各 168 行，24 个角色各有 0～6 阶。mainAttr 按阶累加，3/5 阶非空，mainSkill 引用本阶完整效果，gradeSkill 是效果而非技能等级。79 个独立效果，101003 的 2～6 阶含 10100312 → 10100343。104001 的 0→6 阶包括攻击力 +100、暴伤 +16%、暗属性增幅 +8% 等，六阶引用 104001061。用 `GameUtil.PackHeroAttrModules`（686214）和 `SyncAttrDatas`（368337）验证属性路径，用 `HasElement`（278585）核对本机效果实例。不要把文本或阶数读回当成伤害结算。后续换版本时要重新比对相应表格及调用关系。

## 2026-12-26 日服复核

E 盘 GameAssembly、原始 metadata、现有整理 metadata 的 SHA-256 分别与下文 B5AF96…244F、D04256…1433、407F20…3030 匹配。继续用 current-jp-35107086-2026-12-17/dump.cs 与 JP/tables，不重做提取。表版本仍标明 client_version 为 unverified。

AutoGift 的 TDGameTable.GetData(string) 位于 946731，枚举键为 VString。game.json 中 HERO_FAVORABILITY_GIFT_NUM 和 HERO_FAVORABILITY_ALL_GIFT_NUM 分别为 10 和 20。HeroData.dailyGiftNum 为 uint（1066900），MyPlayerData.baseInfoData、PlayerInfoData.id/giftInfo、Protocal.Cs.HeroSendGiftInfo.get_giftNum() 见 1066989、1067230、1067250、2216325。GiftManager.reqSendgift(CSSendHeroGift) 为实例 void，四个设置参数均为 uint。hero_favorability_gift.json 的十种礼物均在 common_item.json 对应类型 110，空偏好名单的列说明为全员喜爱，hero_favorability_exp.json 为 0–10 级。运行时使用游戏表，资料不证明真实结算、总量更新时间或跨日行为。

2026-12-23 奖励 ABI 更正。既有配对 dump.cs 第 46892 行 Gameplay.UI.Manager.Reward.InteractType 为 class，不能与 WorldInteract 下同名 enum 混淆。ShowReward 的列表、Rewards、RewardShowBundle 重载及 ShowItemServerRewardsNotSort 对应参数在原生 detour 必须为对象指针。只核对参数数目和方法名不足以验证 ABI，须核对完整命名空间、引用/值类型、每个参数宽度及静态/实例接收者。四次既有崩溃对象地址丢失高 32 位，离线生产 detour 高位指针回归修前失败、修后通过。当前客户端安装目录实查为 E:/YostarGames/AZUPRO_JP，下面 D 盘路径属于历史记录；本轮仍按用户指定沿用可读 dump 和 JP 表，未重新生成或证明全部新客户端二进制匹配。

2026-12-23 再核当前 E 盘安装文件，GameAssembly.dll 为 311160832 字节，SHA256 B5AF96A0DF164E246C9C5C89DD8B83CE7359F32D2A390E61681629A0F0EB244F，与上述配对源一致。原始 metadata 文件为 55575188 字节，SHA256 D042563F687437470B9B1E731A9DD4D5C27E592D3972AA1A2DB5411399511433；它与可读输出是不同文件，不混用两者哈希，本轮只读取既有输出。

PR #328 SpecialKiboDaily 复用同一既有 dump。使用的是约 681564 行的 `Lens.Gameplay.UI.PetData`，其中 `special` 为 `Protocal.Cs.PetSpecialType`，`catchItem`、`catchLevel` 为 `uint`。约 2265847 行的枚举显示 0 为普通，1–5 为五种特殊，6 为未定义。`Lens.Gameplay.Modules.Azur.EnemyUnit` 的 `OnEntityDead(EntityHandle)` 与 `OnEntityDying(EntityHandle)` 在约 202053、202056 行，`EntityHandle` 是引用类型。声明无法确认两个回调的实机时序和复生去重。日服评分表有九档，`GetPetGradeNew(ulong)` 返回 `ValueTuple<int,int>`，第二项语义、六维／移速 ID 与 `catchLevel == 0` 是否覆盖全部孵化来源仍待核实。没有生成新 dump。

#326 补证：35107086 dump.cs 第 332140 行 OnEntityDead(int,bool)，194908/194911 行 AOIRangeScale 读写，195102 行 UpdateAOI(Vector3)。EEntityAliveState 仅 Dead 计死亡，不能把 OverHurt 或 Reborn 当作死亡。

#326 沿用既有 35107086 dump.cs，MonsterData.get_SpecialTypeParam 为 EMonsterSpecialType，Normal 为普通，另有 5 个变体。get_ColorfulId 和 get_IsFlash 独立检查。IsEntityDead(int)、GetAllMonsters()、EntityHandle.get_entity() 见 332410、332829、339113。刷新点与 RouteCapture 的场景 100/101 对照 2032 行，剔除 500220、500313 各两个点后为 2028 个。没有以静态点位推断实际在线实体。

客户端重装期间用户明确指定沿用 .temp/ap-metadata-output/current-jp-35107086-2026-12-17/dump.cs 和 D:/AzurPro/AzurPromiliaData/JP/tables/，不重新生成。已整理 metadata 哈希仍为 407F20AB…3030。下方 D 盘安装位置为旧路径，E 盘临时文件不能配对。安装完成后再核实实际安装路径及二进制哈希，当前不声称新客户端已匹配。

2026-12-22 AutoShop 核验：JP TDGoods.get_specialPrice() 返回 int，get_specialTips() 返回 List<string>。goods.json 的 300 行中 97 条非零 specialPrice 均对应 specialTips 的 102|N，specialPrice = 100 × N；mall_shop_goods_superscript.json 角标 102 模板为 -{0}。96 条有价记录可用成交价 × 100 / (100 - N) 整数折算，2050101 免费不反推。不要把 specialPrice 当货币或直接当角标 ID。游戏新版本需复验两表映射。

2026-12-22 #320 材料选择核验：配对 dump 的 TDProducts.get_materialSelect 返回 List<int>，TDProductsMaterialGroupTable.GetMaterialGroupsByGroupID(int) 返回结构体列表，ReqNormalProductStart 第四参为 uint[]。结合 JP products.json、products_material_group.json 和 #320 下单记录，301002 的材料组 18 传行 117/118，库存检查用物品 300000/300001。组 20 的 303001 等同时要求固定材料，1600023 还含两个组。不能用物品号代替行号，也不能覆盖固定投入。此处未在本机游戏内下单。

每次日服游戏更新后，先读本文件，再开始检查 Cabbird 插件。它说明当前可复用的输入、工具、输出路径和验证顺序；目录中的旧文件、表格版本号或一次成功的 dump 都不能单独证明与当前客户端匹配。
- PetData.boxId、PetStore.petBoxNameDict、PetStore.GetPetBoxIdx(ulong) 分别见 681590、681965、682146，类型为 uint、Dictionary<uint, string>、uint。零基键的依据是 KiboOrganize 实际读取时将 GetPetBoxIdx 加一与 boxId/100 比较，再从 names.find(id - 1) 读取。dump 只证明签名。导出与两处放生守卫使用同一编号，实机待检查首末小屋、相邻名称、改名及移动。
- .temp/kibo-348/jp_contract.py 复核 11 个类型 35 项成员及页面名称。C++ 经公开服务调用 UIManager.GetPage 等既有方法及游戏页面控制器，不执行脚本。39 蛋专属形态、15 星彩组、9 档、102 天赋；中文名匹配 258/259，char_kibo 的 104001 对应赠送 500639 保留原名。动态方法与实际响应需实机。
- .temp/map352_jp.py 复核 world_filter_mark 9901–9905/9913，TDWorldArea 是值类型（961621），PageBigMapOptions.taskId（599053）及 TeleportNodeLogicInternal 的目标图归属（599899–911）。.temp/ksa353/jp.cmd 对照 JP 表与技能图鉴，216 根、116 条有效进化、137 种可捕捉、32 种只孵化、18 种赠送。1600050 礼包与 drop 910027 支持 11 种自选蛋。蛋概率为基础概率。
- MapMarkers 的 BagManager.BagItemData.itemNum 是 int，getAllItem() 返回 Dictionary<int, BagManager.BagItemData>（1059762–1059767、1060166），单项仍读 System.Int32，总量改为 int64。传送服务回执 applied_position 回显提交目标，measured_position 才是复测位置，见 include/cabbird/sdk/services/unity.h 和 src/game/azur/azur_unity_adapter.cpp，不能仅按序号变化判成功。
- 外观目录可用 JP unit.json 全部 865 行核对多候选读取，862 行多路径、3 行为空。战报的 PetStore.GetPet(ulong,bool) 在配对 dump.cs 第 682026 行，读资料使用 false，队友数据须分清未采集、未匹配、未同步、未绘制。#356 JP 神秘蛋 552001 和 550001 资源编号有复用，不能把资源键当刷新点身份。
- #126 的 Time、QualitySettings、Application、Debug、Logger、Resources、GC 按现有日服 dump 核对，日志状态取当前 logger，Resources.UnloadUnusedAssets 需实际返回异步任务。方法存在与客户端执行成功要分开记录。
- #317 图鉴基线的账号身份在 JP 复核 get_playerMgr、get_myDisplayPlayerId，目标来源复核 GetAllMonsters 与游戏已有图鉴数据，离线回执不可替代真实网络送达。
- 家园 Req_OperateSeed 在配对 JP dump.cs 第 690765 行为 (HomeOperateAutoWorkType,uint,uint,ulong,OnNetMsgCallback)，il2cpp.h 第 660145、2022205 行核对 List<Lens.Gameplay.UI.CommonItem>。本次验证 26 处声明、67 种子、404 条交易、94 个蛋记录、9 栋加工建筑、10 组选材。products_multi_quality 中 50 个 1–5 星加 5 个 0# 固定产物；cook_icons 275 个配方/品质键中 6 个配方共 24 个高星映射需采用实际产物 ID。#342 EntityHandle 为引用类型，不能拆箱；.temp/suite352/equip_jp.py 复核 29 处合同、147 饰品、1897 级费用、2044 行返还和 10 配方，灵魂精华 CN 77 / JP 80，日服额外 10086、10148、10164 取原名。
- #331 日服 hero 表确认 104001 源千代、112001 姬瑟贝露、101014 兰香子，skill 表覆盖 10400101/02/10/12/13/15/24。现有 dump.cs 第 244272–244315 行为事件和技能槽，271395 充能，272617 nextSkillIndex，291981、293697 为释放行为，301734 GetSkillPlayer 返回字典，370072 CastNextSkill(EntityHandle,int,int) 返回 void。1061475 为奇波技能，1067657 为 FormationHero。1036406–1036454 为 EWorldType，2575747–2576037 为 Scene 布尔加载状态及 SceneManager 活动与叠加场景接口，可与 dungeon_batch_scene_map、world_city 对照。
- KiboSkillAuto #281/#353 的跨语言委托匹配使用 JP `dungeon_material` 92 行核对 10101..10106 对应的六组副本 ID，含 10101→3580、10106→31810。同名检索和数字检索均走已知表键。`.temp/kibo-353/guide.cpp`、`receipt.cpp` 离线回执覆盖切换和延迟达标。
- 放生旧版坐骑速度系数读取 `inventory_native.hpp` 的 `speed`（万分比，10300 对应 103%），`getMountSpeed` 得到的 `mountSpeed` 是独立的面板速度。已用两者高低方向相反的离线个体验证，不能拿一种阈值去比较另一种。`home_talent` 的三级天赋按工种与同仓排名核对，保留并列和功能型区分。
- RarityScan 点表 181 个配置中 179 个为直接 enemy ID，17 组里的 TDUnit 220290、220297 在 JP 表唯一映射为 TDEnemy 310299、310385，歧义不推断。Radar 211 个物种核对 ID、中文名和属性；表的 `texts.ja-JP` 包含汉字，不能独立证明全部日文别名。`home_dorm_scene`→`world_spawner` 核对 22/22 默认造型，外观另核四套解锁道具、Unit 及商城 1040011→104045。
- JP dump 2233868 `SCGachaHistoryNtf` 可读 items/totalCount/nextCursor/hasMore，不提供账号或请求 ID。用日服表核对非空简体文案 24 角色、80 灵子、7 池、5 类型、10 保底，新增 6 项繁中人工繁化。无标识的迟到回执无法仅靠声明判定身份。
- 在已配对 GameAssembly SHA-256 B5AF96A0…244F 上，`.temp/dec26-profile-check.py` 再验 JP profile 的 99 个已登记入口全部吻合，含 6 个 callOffset。FreeFlight 坐骑选择方法对应 dump.cs 1064749，入口 24 字节相符。此结果只验证现有入口，不证明活动游戏对象或回调时序。
- EasyRotation `.temp/ui350/rotjp.py` 对应日服 41 类 117 个声明，`.temp/er288_jp.py` 62 项。复核 hero 111001、两种源千代形态与技能 31001601/31001602。离线碰撞与就绪回放不验证网络时序。
- 小屋整理 #197 的 JP 宠物数据有 259 种，73 种双属性。筛选取元素集合，排序仍保留主属性。原始字典键按零基读取，箱内显示格位从 1 起，缺箱、格位不可读不能当空。离线校验覆盖 73 种，真实 ObservableDictionary 与 ReqSetPetBox 到达顺序需在游戏内核对。
- JP task.json 共 167 行。TDTask 见 dump.cs 959519，HasExecuteTaskById / IsFinishTask / GetTaskIsOpenCondition 和 TaskLockInfo.pass 见 1183948、1183945、1184044、1181934，ReqGetTaskAccept 见 684387。400001 也符合支线表面条件，必须留给家园升级流程。
- TrialKibo 以日服 pet、mount、pet_skin、pet_dna、pet_feature、home_talent 的 rows 和 texts.ja-JP 逐项核对，共 259+259+51+20+234+7+102 行。JP 补回 500639 及 7 条皮肤，不再混入 501017/501018，旧表仍供其他版本。仅前四份差异表在 assets/jp/。复查脚本 .temp/kibo-353/trialtables.py，表证据不证明骑乘、装扮或编队在游戏内生效。
- 家园排班采用 JP home_talent 102 条、生产 19 项、采集 8 项、工效与等级各 100 条、216 条家园奇波、66 条建筑。防具台 20101 与防具铺 20251 需工种 10，采集尺寸从 TDHomeBuildingHomecollection 获取。祭坛 home_drop 七种 288 秒、光暗 792 秒，依各自天赋条件加权。94 条 pet_egg 均 18000 秒。等级差异行缺项用离线样本覆盖，未把假设的缺行记为实服异常。
- AzurWorld.get_WorldMapMgr 见 188301，get_MapMgr 见 188829，后者返回另一个类。世界物件实际生成坐标必须用 WorldMapMgr.GetWorldMapCreatePos(int, out Vector3) 实例方法，布尔返回值见 1027926。自动拾取模型的 GameObject、Transform 与继承 get_name 见 1033779、2566812、2567802、2571044、2571109。测试 .temp/dec26-createpos.cpp 同时模拟两个不同管理器、错误参数形状、找不到坐标与异常返回。
- 探索原生路径核验 get_worldUnitMgr 188285、GetWorldGuid 323755、WorldInteractHost.GetWorldEntity 1033839、GetWorldUnit(ulong) 1043804、WorldInstance.worldUnitID 1049242、WorldUnit.WorldMapId 1054180。WorldEntity 可有对象但无有效编号，保留 64 位场景对象查询。JP worldmap 表 874 条宝箱，2618 条无选项 Item 是散落物。6800 和 6801 有选项的两条对应副本阶段转移，需人工操作。EntityOverlay 的 WorldItemData 继承 get_worldType，见 321297、323816、323938。
- 相机和状态复核。CameraColliderMain 43006–43036、Object 2567787/2568037、Transform 2570842/45、近裁剪面 2546227/30、FOV 2546239/42、相机绑定和骨骼 76181、78180/83/86、78870/73、2553143/46、3054946。Time 2570193/96、Application 2545279/83、QualitySettings 2551586/89 用于时间和帧率回归。
- BetterPose 使用配对 dump.cs 的 PlayableAnimator 418764/767、Animator 3311464/67、Transform 2570768/71/820/823、Behaviour 2565772、SkinnedMeshRenderer 2556924/27/60/63 复核读写和恢复。EntityTeleport 复核原有 229331/230153、230640/231197、265050/265526、332359/339092/339113，未改变底层调用。EquipHelper 核对 147 饰品、1897 等级、2044 返还、10 配方及 29 个类型或方法，三种魂髓沿用日服原名。
- EggHud 与 KiboEggScanner 都按 JP pet_egg 的 20101001、30101001、20201001、30201001 查地区蛋，四条共享 worldItemId 550001，不能按该 ID 直接取首条。551100 的苗鸡可指向 500023、500297 两种头像，不强配其一。其他 37 种物种点按唯一匹配使用头像。
- 捕捉图鉴按 dump.cs 201257 AddEnemyUnit(idx,enemyPackId)、202193 get_EnemyPackId、977254/977257/977284 的 TDEnemyPack，以及 305437–445 的捕捉类型复核。JP world_enemy_group 的 3160 组共 11650 槽全部为 enemy_pack.id，直接查 enemy.id 只能命中 2558。经 enemyId 后仍有 181 槽缺对应 enemy，未与 unitId 强配。172 个普通异号槽中，以静态 petId 代模拟 GetBasePetId 有 171 个可取得 pet 行。组 713 第 0 槽 40311145 → 311145 → 5001341 无 pet 行，实际按运行时 GetBasePetId 与 CanCatchPet，不以静态数推断可捕数量。
- 自动商店从 JP shop_group、shop、goods 核对 11 组 16 店 223 行。按可购买条件有 189 件不同商品，家园 24、尤尼 54、闪亮奇珍 111，其中 97 件减免。2030101 的 specialPrice 9900、specialTips 102|99，成交价 3000，折算原价 300000。SpecialKiboMarkers 图标和投影复核 223205/223307、600058/600090、674207/674219/674222、716255/716318、1121017 及 world_filter_mark 9901–9905。

## 固定位置

- 游戏根目录：`D:/YostarGames/AZUPRO_JP/`
- IL2CPP 二进制：`D:/YostarGames/AZUPRO_JP/GameAssembly.dll`
- 加密 metadata：`D:/YostarGames/AZUPRO_JP/AzurPromiliaJP_Data/il2cpp_data/Metadata/global-metadata.dat`
- 熟悉的 dump 与工具目录：`D:/AzurPro/Cabbird/.temp/ap-metadata-output/`
- metadata 解密器：`D:/AzurPro/Cabbird/.temp/ap-metadata-output/tools/AP-MetadataDecryptor/`
- Il2CppDumper 与匹配配置：`D:/AzurPro/Cabbird/.temp/ap-metadata-output/tools/Il2CppDumper/`
- 当前已整理的 JP 输出：`D:/AzurPro/Cabbird/.temp/ap-metadata-output/current-jp-35107086-2026-12-17/`
- 游戏资源表（与 IL2CPP dump 分开管理）：`D:/AzurPro/AzurPromiliaData/JP/tables/`；版本信息：`D:/AzurPro/AzurPromiliaData/JP/version.json`

输出目录中仍保留 2026-12-02 及更早的历史文件。新版本必须使用新的唯一子目录，禁止覆盖输入、旧 dump 或工具配置。

注意：`D:/AzurPro/Cabbird/.temp/ap-metadata-output/dump.cs` 不是完整的历史基线。检查时发现它在字节偏移 `51,380,224` 处截断于 `|-Nu`，后续为 `84,675,169` 个 NUL 字节；不要用它比较旧/新方法和字段。2026-12-17 输出目录中的 `dump.cs` 没有 NUL 填充并以完整类型声明结束。已核对的旧/新解密 metadata 与 `stringliteral.json` 哈希相同；如需方法/RVA 逐项比较，应从完整、配对的旧输出重新生成，不能把截断文件的差异当成游戏变化。保留这个旧文件，直到确认它没有其他用途。

## 重新生成步骤

1. 先核对游戏客户端实际使用的目录和文件存在、大小、修改时间及 SHA-256。版本号优先从客户端清单/更新记录与 `JP/version.json` 交叉确认；`client_version: unverified` 时，不能把资源构建号当作客户端二进制版本。

   ```powershell
   $gameRoot = 'D:/YostarGames/AZUPRO_JP'
   $gameAssembly = Join-Path $gameRoot 'GameAssembly.dll'
   $encryptedMetadata = Join-Path $gameRoot 'AzurPromiliaJP_Data/il2cpp_data/Metadata/global-metadata.dat'
   Get-Item $gameAssembly, $encryptedMetadata | Select-Object FullName, Length, LastWriteTime
   Get-FileHash $gameAssembly, $encryptedMetadata -Algorithm SHA256
   Get-Content 'D:/AzurPro/AzurPromiliaData/JP/version.json'
   ```

2. 为本次运行指定新的目录，例如 `D:/AzurPro/Cabbird/.temp/ap-metadata-output/current-jp-<构建号>-<日期>/`。保留这次输入的原始哈希，确保两个输入都来自同一客户端安装。
3. 用 `tools/AP-MetadataDecryptor/README.md` 中的命令运行解密器：`decrypt.py <GameAssembly.dll> <global-metadata.dat> <output.dat>`。脚本使用 `pefile` 与 `unicorn`；依赖缺失时用独立 Python venv 安装 `requirements.txt`，不要改动游戏目录或把解密结果写回游戏目录。
4. 用匹配的二进制、解密后 metadata 和独立输出目录运行 Il2CppDumper：

   ```powershell
   $artifactRoot = 'D:/AzurPro/Cabbird/.temp/ap-metadata-output'
   $runDir = Join-Path $artifactRoot 'current-jp-<构建号>-<日期>'
   $decryptedMetadata = Join-Path $runDir 'global-metadata.decrypted.dat'
   $dumpDir = Join-Path $runDir 'dump'
   New-Item -ItemType Directory -Path $dumpDir
   & (Join-Path $artifactRoot 'tools/Il2CppDumper/Il2CppDumper.exe') `
       $gameAssembly $decryptedMetadata $dumpDir
   ```

   工具命令行的三个位置参数依次为 executable、global metadata、output directory；配置文件留在工具目录，不要把输出写入游戏目录。
5. 确认命令成功并且输出包含 `dump.cs`、`il2cpp.h`、`script.json`、`stringliteral.json`、`DummyDll/`；保存输入/输出路径与哈希。失败、metadata 仍加密、输出缺文件或工具报错时，保留错误并停止使用该输出更新 Profile。
6. 把通过基本完整性检查的输出移动到 `ap-metadata-output` 下清楚标注构建号和日期的目录。不要把不同客户端的 metadata 与 `GameAssembly.dll` 混配。旧输出先保留到新 dump 和依赖它的插件验证完毕。

## 与上次 dump 比较并适配插件

遇到“同一物种有多条技能任务”的情况，先用当前日服 `tables/pet.json` 的 `iconographyTaskId` 和 `TDPet.get_iconographyTaskId(): List<int>` 找到该物种实际引用的根，再按 `tables/iconography_task.json` 的 `nextTaskId` 核对阶段。35107086 表有 216 个有效技能根，物种 500367 引用 3115 而不是同条件的 3133；不能按任务条件匹配到的行数要求客户端同步，也不得把表定义当作玩家进度。装备助手还要把 `accessory_level.return_item` 的材料、霊精、微粒和货币全量核对，不以任意一项余额变化替代完整对账。

此核验也适用于每次上游合并，不仅是游戏版本更新。先将每项实际调用与完整配对 dump 的接收者、静态/实例属性、参数、返回值、字段类型和尺寸对应，再对依赖资源的功能核对 JP 表结构、实际行、技能阶段与资源标识。当前可读证据为 current-jp-35107086-2026-12-17/dump.cs、D:/AzurPro/AzurPromiliaData/JP/tables/；D:/AzurPro/AzurPromiliaData/apc/combat_skills.json 只能证明其实际包含的数据，不能未经检查当作完整技能时间轴。无资源依赖需说明源码依据。先适配、后优化，最后对最终源码重新验证；dump 声明存在、资源号未变或构建成功均不能替代行为验证。本次按用户要求覆盖全部插件，后续按当次合并与依赖影响范围核对，具体状态回写 integration-requirements，不重复建立指南。

1. 比较新旧的输入哈希、metadata 哈希、`dump.cs` 声明、方法签名、字段布局和方法 RVA；仅比较文件名、大小或修改时间不够。工具版本或配置变化可能改变生成文件的字节顺序，因此哈希不同也不能单独证明游戏 ABI 改变。
2. 从当前插件构建清单和 `profile/` 找出所有直接使用游戏方法、RVA、签名、偏移、虚表槽、记录布局、表格或资源 ID 的功能。先查高风险插件及其实际调用路径，再按 manifest 覆盖全部插件；不能从“插件能加载”推断功能正常。
3. 当前游戏方法/字段证据必须来自这次确认过配对的 JP dump 与 GameAssembly。兼容数据按 `AGENTS.md` 的 Profile 规则落入统一 `compatibility.profile.json`；用宿主 validator 校验真实入口字节/元数据形状，不猜新偏移，也不只改 JSON 而不接入执行路径。Hook 还要逐项比对 dump 的完整静态/实例签名、请求参数列表、detour 形参数目及 wrapper 模板参数数目；异步回调要独立核对线程域、generation lease、失败回退和副作用是否会被重复触发。
4. 对受影响插件构建相应 target，并运行 `pwsh -NoProfile -File tools/check_plugin_profiles.ps1`（必要时用 `-Plugin <名称>`）及该功能对应的离线/合同验证。游戏对象、帧时序或实际客户端行为才可确认的能力标记为“待日服实机验证”；不可用功能要明确降级，不能静默删除本地能力。
5. 更新后记录原有功能、配置保存、依赖、资源访问、热重载/卸载各自验证到哪一层。构建、离线验证和游戏内验证分别报告，不能混为一谈。

## 当前已核实的输入关系

2026-12-21 的 #302 原生适配使用上述既有可读 dump 和 JP 表，没有重新处理加密输入。当前 GameAssembly.dll 哈希仍为下文 B5AF96A0…244F。15 个计划英雄及 59 个显式技能 ID 均有对应 JP 行，hero_grade 有 0..6 阶级。运行时字段类型和方法形状经公开 IL2CPP V2 服务核对，EntityHandle 是引用类型，CastNextSkill 与 IsInBattle 的参数传对象引用。ConfigObject.pointerOffset 是字段，包装类型通过实际 runtimeType 匹配。TDHero.skillSystem 的 JP 行当前没有末两位为 10 的技能，冷启动后备不能从 skillList 猜造重击 ID。BaseData.get_level 存在，AliveProperty 没有名为 atk/attack/mastery 的属性，冷启动实时值使用公开 GetBattlePropertyCurrentValue 与 EBattlePropertyType.ATK/MASTERY，仓库属性仍单独保留来源。此项为声明和数据证据，不能替代实际施放与游戏时序验证。

2026-12-17 整理出的 metadata SHA-256 为 `407F20AB5B503A3A9EF3846D6C1EA108E2C18C437ECC7AC849799EE196CF3030`，与 2026-12-02 旧 metadata 完全相同；当时安装目录的 `GameAssembly.dll` SHA-256 为 `B5AF96A0DF164E246C9C5C89DD8B83CE7359F32D2A390E61681629A0F0EB244F`，与 `profiles/jp/unity-build-profiles.json` 中 JP 1.0.2 候选源哈希相同。2026-12-17 日服表格版本记录 2,265 张表，raw base/streaming 资源号为 `35107086`，但 `client_version` 是 `unverified`。

因此这批证据表明生成时使用的 IL2CPP 输入与既有 JP 1.0.2 Profile 输入一致，且 metadata 未变化；它不能单独证明全部插件在最新游戏资源/行为下工作正常。资源号更新后，仍需检查依赖变化的插件并做相应功能验证。每次任务都应重新核对上述路径和哈希，不能把这段历史记录当作当前状态。

2026-12-22 本轮增量核对仍使用上述配对可读 dump 与 JP 表，GameAssembly 哈希再次确认一致，未重新解密。卖箱依据 HomeExchangeBoxItemData.exchangeItemId/num 与 get_guid()，ReqAddExchangeBoxItem(int,int,int,Action)；回调仅托管 ManualResetEventSlim(bool)/Set/get_IsSet，不借用其他 UI 回调。烹饪依据 ReqCook(uint,uint,uint,uint[],uint[],Action<int>)、GetDefaultGradeMaterials(int,int) 与 CalculateProductIdFromSelects(int,uint[])，products_multi_quality.json id1001 的五档 productId 验证品质范围。仅属声明/数据与离线合同证据，实际交易、施放、回调时序仍未实测。

2026-12-22 ChiyoTeamAuto 联机锁再次核对同一配对 dump：`Azur.Gameplay.PlayerModule.PlayerManager.otherPlayerUnits` 为 `Dictionary<long, PlayerUnit>`，`playerDataCenter` 为 `PlayerDataCenter`，后者公开 `presentPlayerIds: HashSet<uint>`；`PlayerManager.get_myPlayerId()` 返回 `uint`。判定时只允许唯一 present ID 等于本机 ID 且 otherPlayerUnits 为空时认定单机。集合缺失、为空或不含本机 ID 均保持 Unknown 并阻止强制换人/蓄力推进；识别到联机后在离开副本前锁定。此处使用公开元数据名称/类型，不新增 Profile 偏移；声明与类型匹配不是实际联机行为验证。
