// Included inside the plugin's private namespace. Game captures plain values;
// Worker serializes and writes them through the host's plugin-state storage.

Json ClassMethods(const Runtime& runtime, const char* namespaze, const char* name) {
    Json methods = Json::array();
    auto* klass = runtime.FindClassAnyImage(namespaze, name);
    if (!klass) return methods;
    const auto& api = runtime.Functions();
    void* iterator{};
    while (const auto* method = api.il2cpp_class_get_methods(klass, &iterator)) {
        const auto* methodName = api.il2cpp_method_get_name(method);
        if (!methodName) continue;
        std::string signature = std::string(methodName) + "(";
        for (std::uint32_t index{}; index < api.il2cpp_method_get_param_count(method); ++index) {
            if (index) signature += ",";
            signature += runtime.TypeName(api.il2cpp_method_get_param(method, index));
        }
        signature += ") -> " + runtime.TypeName(api.il2cpp_method_get_return_type(method));
        methods.push_back(std::move(signature));
    }
    return methods;
}

Json ProbeTarget(const Target& target) {
    return {{"mapId", target.mapId}, {"objectId", target.objectId}, {"petId", target.petId},
        {"groupId", target.groupId}, {"specialType", target.specialType}, {"specialValue", target.specialValue},
        {"colorfulId", target.colorfulId}, {"rarity", target.rarity}, {"kind", target.kind},
        {"name", target.name}, {"petName", target.petName}, {"category", target.category},
        {"completion", target.completion}, {"worldId", target.worldId}, {"pointId", target.pointId},
        {"enemyId", target.enemyId}, {"memberIndex", target.memberIndex},
        {"position", {target.position[0], target.position[1], target.position[2]}}};
}

void ProbeStores(const Runtime& runtime, Context& c, Json& probe) {
    const auto& api = runtime.Functions();
    auto* managerClass = runtime.FindClassAnyImage("Lens.Gameplay.UI", "StoreManager");
    probe["storeManagerClass"] = managerClass != nullptr;
    Object* manager{};
    if (managerClass) {
        for (const auto* name : {"get_Instance", "get_instance"}) {
            const auto* getter = runtime.FindMethodBySignature(managerClass, name, {});
            if (getter && Invoke(runtime, getter, nullptr, nullptr, manager) && manager) break;
        }
        for (const auto* name : {"m_instance", "s_Instance", "Instance"}) {
            if (manager) break;
            ReadStaticField(runtime, managerClass, name, "Lens.Gameplay.UI.StoreManager", manager);
        }
    }
    Root managerRoot(runtime, manager);
    probe["storeManagerFound"] = manager != nullptr;
    Object* stores{};
    ReadField(runtime, manager, "m_typeDict",
        "System.Collections.Generic.Dictionary<System.Type,Lens.Gameplay.UI.BaseStore>", stores);
    probe["storeDictFound"] = stores != nullptr;
    probe["stores"] = Json::array();
    Object* mapStore{};
    ForEachDictionaryValue(runtime, stores, [&](Object* store) {
        if (!store) return true;
        const auto name = runtime.TypeName(api.il2cpp_class_get_type(api.il2cpp_object_get_class(store)));
        probe["stores"].push_back(name);
        if (name == "Lens.Gameplay.UI.MapStore") mapStore = store;
        return true;
    });
    Root mapRoot(runtime, mapStore);
    auto* petStore = c.petStore_.Get(runtime);
    probe["petStoreFound"] = petStore != nullptr;
    probe["mapStoreFound"] = mapStore != nullptr;
    probe["mapStoreReachable"] = mapStore != nullptr;
    if (petStore) {
        auto* klass = api.il2cpp_object_get_class(petStore);
        Object* pets{};
        const auto* getOwn = runtime.FindMethodBySignature(klass, "GetOwnPetDic", {});
        if (getOwn) Invoke(runtime, getOwn, petStore, nullptr, pets);
        probe["ownPetDic"] = pets != nullptr;
        const auto* specialMethod = runtime.FindMethodBySignature(klass, "GetIsSpecial", {"System.UInt64"});
        const auto* flashMethod = runtime.FindMethodBySignature(klass, "GetIsFlash", {"System.UInt64"});
        const auto* colorMethod = runtime.FindMethodBySignature(klass, "GetIsColor", {"System.UInt64"});
        probe["hasIsSpecial"] = specialMethod != nullptr;
        probe["hasIsFlash"] = flashMethod != nullptr;
        probe["hasIsColor"] = colorMethod != nullptr;
        const auto ask = [&](const Method* method, std::uint64_t guid) {
            bool answer{};
            void* args[]{&guid};
            return method && guid && Value(runtime, method, petStore, args, answer) ? (answer ? 1 : 0) : -1;
        };
        const Class* petClass{};
        const Field *idField{}, *featureField{}, *specialField{}, *guidField{};
        std::uint32_t count{}, rare{};
        auto& sample = probe["caughtSample"] = Json::array();
        auto& rareList = probe["caughtRareList"] = Json::array();
        ForEachDictionaryValue(runtime, pets, [&](Object* pet) {
            if (!pet) return true;
            ++count;
            const auto* current = api.il2cpp_object_get_class(pet);
            if (current != petClass) {
                petClass = current;
                idField = CheckedField(runtime, pet, "configId", "System.Int32");
                featureField = CheckedField(runtime, pet, "feature", "System.UInt32");
                specialField = CheckedField(runtime, pet, "special", "Protocal.Cs.PetSpecialType");
                guidField = CheckedField(runtime, pet, "guid", "System.UInt64");
            }
            std::int32_t id{};
            std::uint32_t feature{}, special{};
            std::uint64_t guid{};
            if (idField) api.il2cpp_field_get_value(pet, const_cast<Field*>(idField), &id);
            if (featureField) api.il2cpp_field_get_value(pet, const_cast<Field*>(featureField), &feature);
            if (specialField) api.il2cpp_field_get_value(pet, const_cast<Field*>(specialField), &special);
            if (guidField) api.il2cpp_field_get_value(pet, const_cast<Field*>(guidField), &guid);
            if (special || feature) ++rare;
            if (sample.size() < 12 || special || feature) {
                Json row{{"configId", id}, {"feature", feature}, {"special", special},
                    {"name", PetNameOf(c, id)}, {"isSpecial", ask(specialMethod, guid)},
                    {"isFlash", ask(flashMethod, guid)}, {"isColor", ask(colorMethod, guid)}};
                if (sample.size() < 12) sample.push_back(row);
                if (special || feature) rareList.push_back(std::move(row));
            }
            return true;
        });
        probe["caughtPets"] = count;
        probe["caughtRare"] = rare;
    }
    probe["marks"] = Json::array();
    if (mapStore) {
        for (const auto* name : {"m_specialPets", "m_specialPets_sunc"}) {
            Object* list{};
            ReadField(runtime, mapStore, name,
                "System.Collections.Generic.List<Protocal.Cs.WorldSpecialMonster>", list);
            std::int32_t count{};
            if (list) Value(runtime, Member(runtime, list, "get_Count", {}, "System.Int32"), list, nullptr, count);
            probe[std::string(name) + "Count"] = count;
        }
        Object* marks{};
        ReadField(runtime, mapStore, "m_markInfoDic",
            "System.Collections.Generic.Dictionary<System.UInt32,System.Collections.Generic.Dictionary<System.UInt32,"
            "Lens.Gameplay.UI.MapPointItem>>", marks);
        ForEachIntDictionary<std::uint32_t>(runtime, marks, [&](std::uint32_t mapId, Object* entries) {
            std::int32_t count{};
            if (entries) Value(runtime, Member(runtime, entries, "get_Count", {}, "System.Int32"), entries, nullptr, count);
            probe["marks"].push_back({{"map", mapId}, {"count", count}});
            return true;
        });
    }
}

Json ProbeDocument(const Runtime& runtime, Context& c) {
    Json document{{"schemaVersion", 1}, {"currentWorldId", c.worldId_}, {"worldName", c.worldName_},
        {"failure", c.detail_}, {"keywords", c.keywords_}, {"entities", c.entities_}};
    const auto settings = c.options.load();
    const auto& filter = settings ? settings->nameFilter : c.settings.nameFilter;
    document["nameFilter"] = filter;
    std::size_t matching{}, named{}, taken{};
    auto& maps = document["maps"] = Json::object();
    for (const auto& [key, row] : c.known_) {
        static_cast<void>(key);
        if (!row.petName.empty()) ++named;
        if (!filter.empty() && (NameMatches(filter, row.petName) || NameMatches(filter, row.name))) ++matching;
        if (row.completion == c.text.Text("state.caught", "Caught")) ++taken;
        const auto id = std::to_string(row.worldId);
        auto& bounds = maps[id];
        if (bounds.is_null()) bounds = {{"count", 0}, {"min", row.position}, {"max", row.position}};
        bounds["count"] = bounds["count"].get<std::size_t>() + 1;
        for (std::size_t axis{}; axis < 3; ++axis) {
            bounds["min"][axis] = std::min(bounds["min"][axis].get<double>(), row.position[axis]);
            bounds["max"][axis] = std::max(bounds["max"][axis].get<double>(), row.position[axis]);
        }
    }
    document["filterMatches"] = matching;
    document["knownWithName"] = named;
    document["knownTaken"] = taken;
    auto& types = document["types"] = Json::array();
    for (const auto& [id, row] : c.catalog.Types()) types.push_back({{"id", id}, {"show", row.show}, {"name", row.name}});
    auto& entries = document["entries"] = Json::array();
    for (const auto& [spawner, rows] : c.catalog.Entries())
        for (const auto& row : rows) entries.push_back({{"spawner", spawner}, {"collectionId", row.collectionId},
            {"typeId", row.typeId}, {"name", row.name}});
    auto& kinds = document["kinds"] = Json::array();
    for (std::size_t index{}; index < c.kinds_.size(); ++index) {
        const auto id = c.kinds_[index];
        const auto count = c.kindCounts_.find(id);
        Json ids = Json::array();
        for (std::size_t i{}; i < c.wholeMapIds_.size() && i < c.wholeMapIdKinds_.size(); ++i)
            if (c.wholeMapIdKinds_[i] == c.kindNameFor(id)) ids.push_back(c.wholeMapIds_[i]);
        kinds.push_back({{"name", c.kindNameFor(id)}, {"value", id},
            {"count", count == c.kindCounts_.end() ? 0u : count->second}, {"ids", std::move(ids)}});
    }
    auto& targets = document["targets"] = Json::array();
    auto& rare = document["rareDetail"] = Json::array();
    auto& noName = document["noNameDetail"] = Json::array();
    for (const auto& row : c.targets_) {
        targets.push_back(ProbeTarget(row));
        if (row.specialType) rare.push_back(ProbeTarget(row));
        if (row.name.empty() && row.petName.empty() && row.worldId == c.worldId_) {
            Json chain{{"objectId", row.objectId}, {"specialIndex", row.memberIndex}};
            RarePetId(runtime, c, row.objectId, row.memberIndex, &chain);
            noName.push_back(std::move(chain));
        }
    }
    auto& areas = document["areaNames"] = Json::object();
    for (const auto& [id, name] : c.areaNames_) areas[std::to_string(id)] = name;
    document["diagnostics"] = {{"storePets", c.storePets_}, {"remoteGroups", c.remoteGroups_},
        {"remoteRareGroups", c.remoteRareGroups_}, {"entities", c.entities_}, {"mapIdCount", c.mapIdCount_},
        {"catalogTypes", c.catalog.TypeCount()}, {"catalogEntries", c.catalog.EntryCount()},
        {"typeRows", c.catalog.TypeRows()}, {"collectionRows", c.catalog.CollectionRows()},
        {"missingNames", c.catalog.MissingNames()}};
    auto& probe = document["probe"] = c.tableDiagnostics_;
    probe["nodeCount"] = c.nodes_.size();
    probe["appearanceNodes"] = c.appearanceNodes_;
    probe["wholeMapIds"] = c.wholeMapIds_.size();
    probe["wholeMapKinds"] = Json::array();
    for (const auto index : c.wholeMapKinds_)
        if (index < c.kindNames_.size()) probe["wholeMapKinds"].push_back(c.kindNames_[index]);
    probe["wholeMap"] = {{"scanned", c.wholeMapScanned_}, {"withServer", c.wholeMapWithServer_},
        {"noServer", c.wholeMapNoServer_}, {"noSync", c.wholeMapNoSync_}, {"withSpecial", c.wholeMapWithSpecial_},
        {"rare", c.wholeMapRare_}, {"completed", c.wholeMapCompleted_}, {"incomplete", c.wholeMapIncomplete_},
        {"active", c.wholeMapActive_}, {"inactive", c.wholeMapInactive_}, {"states", c.wholeMapStates_},
        {"syncClasses", c.wholeMapSyncClasses_}, {"resultValues", c.wholeMapResultValues_}, {"resultKeys", c.wholeMapResultKeys_}};
    probe["coverage"] = {{"petTotal", c.petTotal_}, {"petKnown", c.petKnown_}};
    auto& nodes = probe["nodes"] = Json::array();
    for (const auto& [id, node] : c.nodes_) nodes.push_back({{"id", id}, {"name", node.name},
        {"pointId", node.pointId}, {"hasPosition", node.hasPosition},
        {"position", {node.position.x, node.position.y, node.position.z}}, {"hasAppearance", node.hasAppearance},
        {"specialType", node.specialType}, {"specialIndex", node.specialIndex}, {"color", node.color}, {"colorful", node.colorful}});
    probe["rareGroups"] = rare;
    probe["enemyNames"] = c.enemyNames_.size();
    probe["enemyGroups"] = c.groupEnemies_.size();
    probe["enemyPacks"] = c.enemyPackEnemy_.size();
    probe["petNames"] = c.petNames_.size();
    auto& packSample = probe["enemyPackSample"] = Json::array();
    for (const auto& [pack, enemy] : c.enemyPackEnemy_) {
        if (packSample.size() >= 6) break;
        packSample.push_back({{"pack", pack}, {"enemy", enemy}});
    }
    auto& petSample = probe["petSample"] = Json::array();
    for (const auto& [id, name] : c.petNames_) {
        if (petSample.size() >= 8) break;
        petSample.push_back({{"id", id}, {"name", name}});
    }
    auto& enemySample = probe["enemyBasePetSample"] = Json::array();
    for (const auto& [id, pet] : c.enemyBasePet_) {
        if (enemySample.size() >= 8) break;
        const auto name = c.enemyNames_.find(id);
        enemySample.push_back({{"enemy", id}, {"basePet", pet},
            {"name", name == c.enemyNames_.end() ? std::string{} : name->second}});
    }
    probe["featureCounts"] = Json::object();
    for (const auto& [id, count] : c.featureCounts_) probe["featureCounts"][std::to_string(id)] = count;
    probe["specialCounts"] = Json::object();
    for (const auto& [id, count] : c.specialCounts_) probe["specialCounts"][std::to_string(id)] = count;
    ProbeStores(runtime, c, probe);
    struct ClassProbe { const char* namespaze; const char* name; };
    constexpr ClassProbe classes[]{
        {"Azur.Gameplay.Table", "TDWorldmap"}, {"Azur.Gameplay.Table", "TDWorldCollecting"},
        {"Azur.Gameplay.Table", "TDWorldCollectingType"}, {"Azur.Gameplay.Table", "TDPet"},
        {"Azur.Gameplay.Table", "TDPetRare"}, {"Azur.Gameplay.Table", "TDPetColor"},
        {"Azur.Gameplay.Table", "TDPetGrade"}, {"Lens.Gameplay.UI", "StoreManager"},
        {"Lens.Gameplay.UI", "PetStore"}, {"Lens.Gameplay.UI", "PetData"},
        {"Lens.Gameplay.UI", "MapStore"}, {"Lens.Gameplay.UI", "BaseStore"},
        {"Azur.Gameplay.Table", "TDPetSkin"}, {"Azur.Gameplay.Table", "TDEnemy"},
        {"Azur.Gameplay.Table", "TDEnemyPack"}, {"Azur.Gameplay.Table", "TDEnemyGroup"},
        {"Azur.Gameplay.Table", "TDWorldEnemyGroup"}, {"Azur.Gameplay.Table", "TDPetTable"},
        {"Azur.Gameplay.Table", "TDEnemyTable"}, {"Azur.Gameplay.Table", "TDEnemyPackTable"},
        {"Azur.Gameplay.Table", "TDPetSpecial"}, {"Azur.Gameplay.Table", "TDPetRace"},
        {"Azur.Gameplay.Table", "TDPetFeature"}, {"Azur.Gameplay.Table", "TDPetDna"},
        {"Azur.Gameplay.Table", "TDPetDnagrade"}, {"Azur.Gameplay.Table", "TDPetCatchitem"},
        {"Azur.Gameplay.Table", "TDPetCatchitemWorld"}, {"Azur.Gameplay.Table", "TDPetCatchFactor"},
        {"Lens.Gameplay.Modules.Azur", "EWorldObjectType"}, {"Lens.Gameplay.Modules.Azur", "AzurWorld"},
        {"Azur.Gameplay.World.WorldInteract", "WorldInteractObject"}, {"Azur.Gameplay.Units.World", "WorldUnit"},
        {"Lens.Gameplay.Modules.BigWorld", "WorldEntity"}, {"Azur.Gameplay.Core.Table", "TableMgr"}};
    auto& schemas = document["classes"] = Json::object();
    for (const auto& klass : classes)
        schemas[std::string(klass.namespaze) + "." + klass.name] = ClassMethods(runtime, klass.namespaze, klass.name);
    return document;
}

void CABBIRD_CALL WriteProbe(void* raw, CabbirdGenerationHandleV1) noexcept {
    auto& c = *static_cast<Context*>(raw);
    bool saved{};
    try {
        const auto snapshot = std::move(c.probeExportSnapshot);
        const auto document = snapshot->dump(2);
        saved = Succeeded(c.storage->write_atomic(c.storage->user, StringView("rarity-scan-probe.json"),
            {reinterpret_cast<const std::uint8_t*>(document.data()), document.size()}));
    } catch (...) {}
    if (c.core && c.core->log) c.core->log(c.core->user,
        saved ? CABBIRD_CORE_LOG_LEVEL_V1_INFO : CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
        StringView(saved ? "RarityScan: saved rarity-scan-probe.json in plugin state" : "RarityScan: diagnostic export failed"));
    c.probeExportPhase.store(saved ? ExportPhase::Saved : ExportPhase::Failed);
}

void QueueProbeExport(const Runtime& runtime, Context& c) {
    if (c.probeExportPhase.exchange(ExportPhase::Writing) == ExportPhase::Writing) return;
    try {
        if (!c.storage || !c.storage->write_atomic || !c.scheduler || !c.scheduler->schedule)
            throw std::runtime_error("Diagnostic export storage is unavailable");
        c.probeExportSnapshot = std::make_shared<const Json>(ProbeDocument(runtime, c));
        CabbirdGenerationHandleV1 task{};
        if (Succeeded(c.scheduler->schedule(c.scheduler->user, 0, WriteProbe, &c, &task))) return;
    } catch (...) {}
    c.probeExportSnapshot.reset();
    c.probeExportPhase.store(ExportPhase::Failed);
}
