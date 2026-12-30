    // A known publisher route opens the matching native control, including
    // language and realm. The small caption is intentionally not a link.
    struct TaskRoute {string_view site,path,first,second;};
    static const TaskRoute* GuideTask(const readings::Link& source) {
        if (source.object || source.historical || source.shelf || source.manual.first!=web::life::Count ||
            source.guide || !source.entryKey.empty() || (source.note && !source.note->fields.empty())) return nullptr;
        static constexpr TaskRoute routes[]{
            {"ale","characters","hero","squad"},
            {"ale","characters/early-game","hero","team"},
            {"ale","damage-formula","strike","fit"},
            {"ale","damage-formula/verification","verify:3","strike"},
            {"ale","dungeons","stage","strike"},
            {"ale","farm","home","staff"},
            {"ale","farm/kibo-food","food","work"},
            {"ale","farm/kibo-roster","roster","staff"},
            {"ale","farm/seeds","@seeds","make"},
            {"ale","farm/weekly-buyout","shops","sell"},
            {"ale","guides/anima-exp","soul","anima"},
            {"ale","guides/battle-food","food","strike"},
            {"ale","guides/crystals","xp","train"},
            {"ale","guides/elements","elements","squad"},
            {"ale","guides/equipment-cost","gear","make"},
            {"ale","guides/exploration","map","field"},
            {"ale","guides/farm-skills","talent","staff"},
            {"ale","guides/genes","breed","factor"},
            {"ale","guides/ingots","make","delivery"},
            {"ale","guides/particle-exchange","particles","make"},
            {"ale","guides/stations","staff","@facilities"},
            {"ale","kibos","kibo","map:kibo"},
            {"ale","kibos/capture/success-rate","verify:1","catch"},
            {"ale","kibos/growth","grow","kibo"},
            {"ale","kibos/riding","mount","@saddles"},
            {"ale","kibos/usage","kibo","roster"},
            {"ale","map","map","regions"},
            {"ale","materials","item","make"},
            {"ale","materials/crafting-planner","make","item"},
            {"ale","materials/delivery-quest-calculator","delivery","make"},
            {"ale","materials/monster-materials","enemy","item"},
            {"ale","materials/reverse-lookup","item","make"},
            {"ale","progression/characters","train","xp"},
            {"ale","progression/equipment","gear","build"},
            {"ale","progression/spirits","soul","anima"},
            {"ale","verification/attack-formula","verify:2","strike"},
            {"ale","verification/kr-official-probabilities","observe","pull"},
            {"apcodes","banners","observe","pull"},
            {"apcodes","characters","hero","train"},
            {"apcodes","codes","codes","routine"},
            {"apcodes","codes/changelog","codes","routine"},
            {"apcodes","kibo","kibo","map:kibo"},
            {"apcodes","reroll","start","observe"},
            {"apcodes","sigils","elements","squad"},
            {"apcodes","teams","team","squad"},
            {"apcodes","tools/can-i-play","device","codes"},
            {"apcodes","tools/map-tools","map","field"},
            {"apcodes","tools/pc-spec-check","device","routine"},
            {"apcodes","tools/team-builder","squad","team"},
            {"apdb","characters","hero","train"},
            {"apdb","codes","codes","routine"},
            {"apdb","elements","elements","squad"},
            {"apdb","equipment","gear","build"},
            {"apdb","kibo","kibo","grow"},
            {"apdb","kibo-calculator","grow","iv"},
            {"apdb","map","map","field"},
            {"apdb","mounts","mount","@saddles"},
            {"apdb","tools/kibo-calculator","grow","iv"},
            {"azupuro","anima","soul","anima"},
            {"azupuro","calendar","routine","observe"},
            {"azupuro","characters","hero","train"},
            {"azupuro","characters/starborn-female","hero:199001","squad"},
            {"azupuro","characters/starborn-male","hero:199002","squad"},
            {"azupuro","eggs","egg","hatch"},
            {"azupuro","eggs/route","eggrun","hatch"},
            {"azupuro","gear","gear","build"},
            {"azupuro","gear/optimize","fit","gear"},
            {"azupuro","glossary","names","tutorial"},
            {"azupuro","history","drawlog","observe"},
            {"azupuro","homestead","home","staff"},
            {"azupuro","hunt","map:kibo","catch"},
            {"azupuro","items","item","make"},
            {"azupuro","kibo","kibo","grow"},
            {"azupuro","kibo-duel","arena:1","duel"},
            {"azupuro","map","map","field"},
            {"azupuro","market","sell:finish","sell"},
            {"azupuro","planner","train","soul"},
            {"azupuro","tier","tiers","rating"},
            {"azuwiki","characters","hero","train"},
            {"azuwiki","chipo","kibo","grow"},
            {"azuwiki","codex","names","tutorial"},
            {"azuwiki","equip","gear","build"},
            {"azuwiki","explore/evolution","grow","kibo"},
            {"azuwiki","explore/glossary","names","tutorial"},
            {"azuwiki","explore/resources","item","map:item"},
            {"azuwiki","factors","factor","breed"},
            {"azuwiki","gacha","observe","pull"},
            {"azuwiki","guides/character-growth","train","xp"},
            {"azuwiki","guides/team-building","squad","team"},
            {"azuwiki","items-extra","item","make"},
            {"azuwiki","map","map","field"},
            {"azuwiki","planner","train","grow"},
            {"azuwiki","reison","soul","anima"},
            {"azuwiki","stages","stage","strike"},
            {"azuwiki","tierlist","rating","team"},
            {"azuwiki","tools","names","routine"},
            {"azuwiki","world","map","field"},
            {"badagyeol","characters","hero","train"},
            {"badagyeol","map","map:kr","field"},
            {"badagyeol","routes","map:kr","field"},
            {"badagyeol","topics/combat","strike","elements"},
            {"badagyeol","topics/field","map:kr","field"},
            {"badagyeol","topics/growth","grow","train"},
            {"badagyeol","topics/kibo","kibo","map:kr"},
            {"badagyeol","topics/life","life","staff"},
            {"dex","characters","hero","train"},
            {"dex","codes","codes","routine"},
            {"dex","elements","elements","squad"},
            {"dex","kibo","kibo","grow"},
            {"dex","map","map","field"},
            {"dex","map/charlulu-village","map:200000","field"},
            {"dex","map/farm","map:701001","home"},
            {"dex","map/fleece-city","map:101000","field"},
            {"dex","map/sprout-valley","map:100000","field"},
            {"dex","news/azur-promilia-pre-download-system-requirements","device:2","routine"},
            {"dex","tools/team-builder","squad","team"},
            {"ennead","anima","soul","anima"},
            {"ennead","characters","hero","train"},
            {"ennead","eggs","egg","hatch"},
            {"ennead","eggs/guide","hatch","breed"},
            {"ennead","exp-calculator","xp","soul"},
            {"ennead","factors","factor","breed"},
            {"ennead","field-exp","study","map"},
            {"ennead","food","food","make"},
            {"ennead","gear","gear","build"},
            {"ennead","gear/crafting","make","gear"},
            {"ennead","gear/sets","gear","build"},
            {"ennead","items","item","make"},
            {"ennead","kibo","kibo","map:kibo"},
            {"ennead","kibo-optimizer","grow","iv"},
            {"ennead","library","reading","@task"},
            {"ennead","map","map","field"},
            {"ennead","ranch","ranch","staff"},
            {"ennead","requests","@entrust","stage"},
            {"ennead","sell-goods","sell","shops"},
            {"ennead","star-blessings","blessing","train"},
            {"ennead","stations","@facilities","staff"},
            {"ennead","talent-planner","train","blessing"},
            {"ennead","work","work","staff"},
            {"eog","characters","hero","train"},
            {"eog","teams","team","squad"},
            {"handbook","character","hero","train"},
            {"handbook","codes","codes","routine"},
            {"handbook","equipment","gear","build"},
            {"handbook","kibo","kibo","grow"},
            {"handbook","lingzi","soul","anima"},
            {"handbook","map","map","field"},
            {"hideout","abyss","@abyss","stage"},
            {"hideout","achievements","achieve","routine"},
            {"hideout","aptitude-roller","iv","grow"},
            {"hideout","character-information","hero","train"},
            {"hideout","character-information/starborn-female","hero:199001","squad"},
            {"hideout","character-information/starborn-male","hero:199002","squad"},
            {"hideout","community/teams","team","squad"},
            {"hideout","database","names","life"},
            {"hideout","database/accessories","gear","build"},
            {"hideout","database/eggs","egg","hatch"},
            {"hideout","database/fishing","life","map"},
            {"hideout","database/food","food","make"},
            {"hideout","database/homestead-buildings","@facilities","tech"},
            {"hideout","database/homestead-crops","@seeds","make"},
            {"hideout","database/homestead-orders","@orders","make"},
            {"hideout","database/homestead-talents","talent","staff"},
            {"hideout","database/items","item","make"},
            {"hideout","database/keywords","names","tutorial"},
            {"hideout","database/kibo","kibo","map:kibo"},
            {"hideout","database/saddles","@saddles","mount"},
            {"hideout","database/soul-essences","soul","anima"},
            {"hideout","dungeons","stage","strike"},
            {"hideout","egg-planner","hatch","breed"},
            {"hideout","egg-route","eggrun","hatch"},
            {"hideout","homestead-guide","home","tech"},
            {"hideout","homestead-optimizer","staff","work"},
            {"hideout","interactive-map","map","field"},
            {"hideout","kibo-duel-damage","duel","arena:3"},
            {"hideout","kibo-duel-ranked","arena:5","duel"},
            {"hideout","kibo-duel-roles","arena:4","duel"},
            {"hideout","kibo-hunt","map:kibo","catch"},
            {"hideout","kibo-locations","map:kibo","kibo"},
            {"hideout","letters","reading","@task"},
            {"hideout","quests","@task","stage"},
            {"hideout","readings","reading","@task"},
            {"hideout","tutorials","tutorial","@guide"},
            {"hideout","world","map","field"},
            {"hub","characters","hero","train"},
            {"hub","characters/tushan-xiaoyu/progression","train:101010","hero:101010"},
            {"hub","cuisine","food","make"},
            {"hub","equipment","gear","build"},
            {"hub","guides/codes","codes","routine"},
            {"hub","homestead","home","tech"},
            {"hub","homestead/building","@facilities","tech"},
            {"hub","homestead/order","@orders","make"},
            {"hub","homestead/product","@products","make"},
            {"hub","homestead/product/page/2","@products","make"},
            {"hub","homestead/shop","shops","sell"},
            {"hub","items","item","make"},
            {"hub","kibo","kibo","map:kibo"},
            {"hub","lingzi","soul","anima"},
            {"hub","stages","stage","strike"},
            {"hub","tools/factor-lookup","factor","breed"},
            {"hub","tools/interactive-map","map","field"},
            {"hub","tools/kibo-matcher","squad","grow"},
            {"hub","tools/leveling-calculator","xp","grow"},
            {"hub","tools/name-lookup","names","kibo"},
            {"huginn","builds","build","strike"},
            {"huginn","coupons","codes","routine"},
            {"huginn","growth","grow","train"},
            {"huginn","kibo","kibo","map:kibo"},
            {"huginn","probability","rates","observe"},
            {"huginn","rotation","strike:1","squad"},
            {"huginn","teams","team","squad"},
            {"huginn","types","elements","kibo"},
            {"kibosoku","characters","hero","train"},
            {"kibosoku","kibo","kibo","grow"},
            {"meta","builder","squad","team"},
            {"meta","characters","hero","train"},
            {"meta","coupons","codes","routine"},
            {"meta","guides/accessory-sets","gear","fit"},
            {"meta","guides/bosses","enemy","strike"},
            {"meta","guides/daily","routine","shops"},
            {"meta","guides/element-chart","elements","squad"},
            {"meta","guides/equipment","gear","fit"},
            {"meta","guides/items","item","make"},
            {"meta","guides/kibo-stats","iv","grow"},
            {"meta","guides/material-calculator","train","make"},
            {"meta","guides/mounts","mount","@saddles"},
            {"meta","guides/observe-calculator","pull","observe"},
            {"meta","guides/pc-guide","device:3","routine"},
            {"meta","guides/soulessences","soul","anima"},
            {"meta","kibos","kibo","grow"},
            {"meta","map","map:kr","field"},
            {"nod","map","map","field"},
            {"nod","mechanics/kibo-guide-catch","catch","rates"},
            {"nod","mechanics/kibo-guide-comprehension","iv","grow"},
            {"nod","mechanics/kibo-guide-hatching","hatch","breed"},
            {"nod","mechanics/kibo-guide-labor","staff","talent"},
            {"owl","anima","soul","anima"},
            {"owl","characters","hero","train"},
            {"owl","codes","codes","routine"},
            {"owl","kibo","kibo","grow"},
            {"owl","story","@task","reading"},
            {"piglife","banners","observe","pull"},
            {"piglife","characters","hero","train"},
            {"piglife","encounters","map:kibo","catch"},
            {"piglife","kibo","kibo","grow"},
            {"piglife","places","map","field"},
            {"piglife","pools","observe","pull"},
            {"piglife","spirits","soul","anima"},
            {"tools","ascension-calculator","train","xp"},
            {"tools","best-kibo-for","work","staff"},
            {"tools","characters","hero","train"},
            {"tools","codes","codes","routine"},
            {"tools","elements","elements","squad"},
            {"tools","events","routine","observe"},
            {"tools","evolution-calculator","grow","rates"},
            {"tools","factors","factor","breed"},
            {"tools","gear-sets","gear","build"},
            {"tools","glossary","names","tutorial"},
            {"tools","guides/kibo-factor-mutation-and-breeding","breed","factor"},
            {"tools","guides/shiny-coins-and-merchant-trading-guide","sell","shops"},
            {"tools","homestead-planner","staff","tech"},
            {"tools","kibo","kibo","grow"},
            {"tools","kibo-duel","duel","arena:1"},
            {"tools","kibo-finder","map:kibo","kibo"},
            {"tools","lingzi","soul","anima"},
            {"tools","recipes","food","make"},
            {"tools","team-synergy","squad","elements"},
            {"tools","trade-calculator","sell","make"},
            {"wiki","characters","hero","train"},
            {"wiki","equip","gear","build"},
            {"wiki","factors","factor","breed"},
            {"wiki","gacha","observe","pull"},
            {"wiki","items","item","make"},
            {"wiki","kibo","kibo","grow"},
            {"wiki","map","map","field"},
            {"wiki","plan","train","grow"},
            {"wiki","spirits","soul","anima"},
            {"wiki","stages","stage","strike"},
            {"wiki","world","map","field"},
            {"yuan","characters","hero","train"},
            {"yuan","community/builds","build","strike"},
            {"yuan","community/damage","strike","squad"},
            {"yuan","community/housing","home","tech"},
            {"yuan","community/teams","team","squad"},
            {"yuan","kibo","kibo","grow"},
            {"yuan","kibo/elements","elements","kibo"},
            {"yuan","kibo/riding","mount","@saddles"},
            {"yuan","kibo/work","work","staff"},
            {"yuan","systems/abyss","@abyss","stage"},
            {"yuan","systems/achievements","achieve","routine"},
            {"yuan","systems/banners","observe","pull"},
            {"yuan","systems/character-level","xp","train"},
            {"yuan","systems/combat","strike","elements"},
            {"yuan","systems/elements","elements","squad"},
            {"yuan","systems/entrust","@entrust","stage"},
            {"yuan","systems/gacha","observe","pull"},
            {"yuan","systems/gear","gear","build"},
            {"yuan","systems/home-level","@levels","tech"},
            {"yuan","systems/home-tech","tech","make"},
            {"yuan","systems/housing","home","tech"},
            {"yuan","systems/kibo","kibo","grow"},
            {"yuan","systems/kibo-eggs","hatch","breed"},
            {"yuan","systems/kibo-level","grow","iv"},
            {"yuan","systems/lingzi","soul","anima"},
            {"yuan","systems/lingzi-level","soul","anima"},
            {"yuan","systems/servers","device:4","codes"},
            {"yuan","systems/stargift","blessing","train"},
        };
        string_view languageKey;
        auto site=source.site->key;
        auto subject=readings::Subject(*source.site,source.page->path,languageKey);
        auto p=std::lower_bound(std::begin(routes),std::end(routes),std::pair{site,subject},[](auto& r,auto& key) {
            return std::pair{r.site,r.path}<key;
        });
        return p!=std::end(routes) && p->site==site && p->path==subject ? p : nullptr;
    }
    string TaskHeading(string_view target) const {
        auto field=target.substr(0,target.find(':'));
        if (field.starts_with('@')) if (auto* section=readings::ShelfByKey(field.substr(1))) return ShelfTitle(*section);
        if (field=="device") return ClientTitle();
        if (field=="regions") return RegionTitle();
        if (field=="drawlog") return ReviewTitle();
        if (field=="tiers") return TierTitle();
        if (field=="rating") return RatingTitle();
        if (field=="roster") return FarmTitle();
        if (field=="delivery") return DeliveryTitle();
        if (field=="verify") return VerifyTitle();
        if (field=="particles") return ParticleTitle();
        if (field=="weave") return WeaveTitle();
        if (field=="heal") return HealTitle();
        if (field=="runs") return TideTitle();
        if (field=="start") return StartTitle();
        if (field=="names") return LookupTitle();
        if (field=="iv") return VitalTitle();
        if (field=="grow") return GrowTitle();
        if (field=="eggrun") return WalkTitle();
        if (field=="hatch") return say("孵化试算","孵化試算","孵化の試算");
        if (field=="breed") return BreedTitle();
        if (field=="catch") return CatchName();
        if (field=="rates") return RatesName();
        if (field=="duel") return DuelName();
        if (field=="arena") return LeagueName();
        if (field=="train") return TrainName();
        if (field=="xp") return ExperienceName();
        if (field=="soul") return SoulName();
        if (field=="routine") return RoutineTitle();
        if (field=="staff") return StaffTitle();
        if (field=="squad") return SquadName();
        if (field=="fit") return FitTitle();
        if (field=="strike") return target=="strike:1"?CycleTitle():StrikeTitle();
        if (field=="sell") return target=="sell:finish"?say("末道收益","末道收益","仕上げの利益"):SaleTitle();
        if (field=="shops") return ShopTitle();
        if (field=="make") return MakeName();
        if (field=="tech") return ResearchName();
        if (field=="mount") return RidingTitle();
        if (field=="elements") return ElementTitle();
        if (field=="observe") return ObserveTitle();
        if (field=="pull") return say("观测预算","觀測預算","観測の計画");
        if (field=="map" && target.find(':')!=target.npos) {
            if (target=="map:kr") return Label("map")+" · KR";
            if (auto id=readings::Number(target.substr(4))) return Escape(Zone(JapaneseMap(),id,true))+" · "+Label("map");
            return Label(target.substr(4))+" · "+Label("map");
        }
        return Label(field);
    }
    Filter TaskFilter(string_view target) const {
        auto dest=f;
        dest.q.clear();dest.page=1;dest.entry=dest.atlasPick=0;
        dest.reference.clear();dest.collection.clear();dest.within.clear();dest.site.clear();dest.topic.clear();dest.original.clear();
        dest.survey={};dest.plan={};
        auto i=target.find(':');
        auto group=target.substr(0,i),opt=i==target.npos?string_view{}:target.substr(i+1);
        if (group.starts_with('@')) {
            dest.book="sources";dest.collection=group.substr(1);dest.site="archive";
        } else if (auto list=toolbox::Fields(group);!list.empty()) {
            dest.book="tools";dest.plan.mode=group;
            dest.plan.values=toolbox::Initial(list);
            if (!opt.empty()) {
                auto x=readings::Number(opt);
                dest.plan.calculated=true;
                if (group=="strike") {dest.plan.values[encounter::Mode]=x;dest.plan.values[49]=5;}
                else if (target=="sell:finish") {
                    dest.plan.values[14]=1;dest.plan.values[5]=1;dest.plan.values[7]=6;dest.plan.values[26]=5;
                } else if (group=="sell") dest.plan.values[17]=x;
                else dest.plan.values[0]=x;
            }
        } else if (group=="map") {
            dest.book="map";
            if (opt=="kr") dest.survey.base="kr";
            else if (auto id=readings::Number(opt)) dest.survey.plane=id;
            else dest.survey.layer=opt;
        } else {
            dest.book=group;
            if (!opt.empty()) dest.entry=readings::Number(opt);
        }
        return dest;
    }
    string TaskURL(string_view target) const {
        auto x=TaskFilter(target);
        if (x.book=="sources") return ShelfURL(x.collection);
        if (x.book=="map") return MapURL(x);
        if (x.book=="tools") {
            if (x.plan.mode=="strike" && x.plan.values[encounter::Mode]) return CycleAddress();
            if (target=="sell:finish") return DraftURL(x.plan.mode,x.plan.values,"prices");
            if (x.plan.mode=="arena") return DraftURL(x.plan.mode,x.plan.values,"arena");
            if (!x.plan.calculated) return ToolAddress(x.plan.mode);
        }
        auto href=AtlasUrl(x,x.book,x.entry,true);
        if (href.ends_with("#view")) href.replace(href.rfind('#')+1,string::npos,"entries");
        return href;
    }
    string NativeTask(const TaskRoute& task) const {
        auto dest=TaskFilter(task.first);
        auto primary=TaskHeading(task.first);
        string out="<section class=guide-task><nav class=atlas-links>"+Choice(TaskURL(task.first),primary+" ↗",false)+
            Choice(TaskURL(task.second),TaskHeading(task.second)+" →",false);
        if (task.first=="map:egg" || task.first=="hatch") out+=Choice(ToolAddress("breed"),BreedTitle(),false);
        if (task.first=="train" || task.first=="xp") out+=Choice(ToolAddress("grow"),GrowTitle(),false);
        if (task.first=="fit") out+=Choice(ToolAddress("strike"),StrikeTitle(),false);
        if (task.first=="gear" || task.first=="soul") out+=Choice(ToolAddress("fit"),FitTitle(),false);
        if (task.first=="soul" || task.first=="squad") out+=Choice(ToolAddress("strike"),StrikeTitle(),false);
        if (task.first=="map:kibo") out+=Choice(ToolAddress("catch"),CatchName(),false);
        if (task.first=="staff") out+=Choice(ToolAddress("make"),MakeName(),false);
        out+="</nav>";
        auto view=AtlasView(dest,data);
        if (dest.book=="sources") out+="<h2>"+primary+"</h2>"+view.SourceResults();
        else if (dest.book=="tools") {
            out+=view.ToolContent();
        } else {
            if (!dest.entry && dest.book!="map") out+="<h2>"+primary+"</h2>";
            out+=view.Content();
        }
        return out+"</section>";
    }
