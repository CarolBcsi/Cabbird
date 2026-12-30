    string GrowTitle() const { return say("奇波养成","奇波養成","キボ育成"); }
    string BreedTitle() const { return say("繁育与因子","繁育與因子","孵化と因子"); }
    const lab::Source* PetData(bool breed) const {
        if (!data.matches) return nullptr;
        auto& tables=data.matches->laboratories;
        int wanted=lang==2?1:lang==3?0:2;
        for (int i:{wanted,2,1,0}) if (tables[i+(breed?3:0)]) return tables[i+(breed?3:0)];
        return nullptr;
    }
    string PetByline(const lab::Source& src) const {
        auto ed=src.language=="ja"?"日本語":src.language=="en"?"English":"繁體中文";
        string out=Credit("PromiliaDex · "s+ed);
        if ((lang<2 && src.language!="zh-Hant") || (lang==2 && src.language!="ja") ||
            (lang==3 && src.language!="en")) out+=" · "+say("所选语言暂缺","所選語言暫缺","選択した言語は未収録です");
        else if (!lang) out+=" · "+say("名称优先用简中图鉴，缺项沿用繁中","名稱優先用簡中圖鑑，缺項沿用繁中",
                                      "簡体字名を優先し、未収録名は繁体字です");
        return "<p class=atlas-meta>"+out+"</p>";
    }
    string PetStudyURL(int pet,bool breeding,int egg=0,int gene=0) const {
        auto v=toolbox::Initial(toolbox::Fields(breeding?"breed":"grow"));
        v[0]=pet;
        if (breeding) { v[1]=egg;v[2]=gene; }
        return DraftURL(breeding?"breed":"grow",v,gene?"gene":egg?"shell":"estimate");
    }
    string PetTools(int id) const {
        string out=VitalJump(id);
        if (auto s=PetData(false);s && s->pets.contains(id))
            out+=Choice(PetStudyURL(id,false),GrowTitle(),false);
        if (auto s=PetData(true);s && s->pets.contains(id))
            out+=Choice(PetStudyURL(id,true),BreedTitle(),false);
        return out;
    }
    string PetLinks(string_view book,int id) const {
        if (book!="egg" && book!="factor") return {};
        auto* s=PetData(true);
        if (!s || (book=="egg"?!s->eggs.contains(id):!s->factors.contains(id))) return {};
        auto link=book=="egg"?PetStudyURL(0,true,id):PetStudyURL(0,true,0,id);
        return "<nav class=atlas-links>"+Choice(link,book=="egg"?
            say("原蛋规则与相对权重","原蛋規則與相對權重","タマゴのルールと相対ウェイト"):
            say("因子连锁与适用奇波","因子連鎖與適用奇波","因子チェインと対応キボ"),false)+"</nav>";
    }
    string TrialPet(const lab::Pet& pet) const {
        auto name=PetTitle(pet.id);
        if (name.empty() || name.front()=='#') return pet.name;
        return name;
    }
    ListByName TrialPets(const lab::Source& s) const {
        ListByName opts;
        for (auto& [id,pet]:s.pets) opts.emplace_back(TrialPet(pet)+" · "+to_string(id),id);
        std::sort(opts.begin(),opts.end());
        return opts;
    }
    string TrialSpecies(const lab::Pet& pet,bool breeding) const {
        auto name=TrialPet(pet);
        string text="<header class=pulse-lead><figure>"+Portrait(f,pet.id,124)+"</figure><div><h3>"+Escape(name)+
            "</h3><p class=atlas-meta>"+(name==pet.name?""s:Escape(pet.name)+" · ")+"#"+to_string(pet.id)+" · "+
            say("阶段","階段","進化段階")+" "+to_string(pet.stage)+" · "+say("稀有度","稀有度","レア度")+" "+to_string(pet.rarity)+
            "</p><nav class=atlas-links>";
        if (atlas::Find(data.pets,pet.id,f.region))
            text+=Choice(AtlasUrl(f,"kibo",pet.id),Label("kibo")+say("图鉴","圖鑑","図鑑"),false);
        if (const auto* other=PetData(!breeding);other && other->pets.contains(pet.id))
            text+=Choice(PetStudyURL(pet.id,!breeding),breeding?GrowTitle():BreedTitle(),false);
        auto wild=TopicFilter(f,3),hatch=TopicFilter(f,-5);
        wild.species=hatch.species=pet.id;
        if (pet.id==500003 || pet.id==500004 || pet.id==500093 || pet.id==500047)
            text+=Choice(ToolAddress("heal"),HealTitle(),false);
        return text+VitalJump(pet.id)+Choice(Url(wild,"view"),say("野外日报","野外日報","フィールド日報"),false)+
            Choice(Url(hatch,"view"),say("孵化实测","孵化實測","孵化集計"),false)+"</nav></div></header>";
    }
    static string LabGrid(const string& head,const string& rows) {
        return "<div class=pulse-grid tabindex=0><table><thead><tr>"+head+"</tr></thead><tbody>"+rows+"</tbody></table></div>";
    }
    static string LabHead(std::initializer_list<string> labels) {
        string out;
        for (auto& label:labels) out+="<th scope=col>"+label+"</th>";
        return out;
    }
    static string LabRow(std::initializer_list<string> cells,bool marked=false) {
        string out=marked?"<tr class=pulse-on>":"<tr>";
        bool first=true;
        for (auto& cell:cells) {
            out+=first?"<th scope=row>"+cell+"</th>":"<td>"+cell+"</td>";
            first=false;
        }
        return out+"</tr>";
    }
    static string ReferenceName(const std::map<int,string>& names,int id) {
        return names.contains(id)?Escape(names.at(id)):"#"+to_string(id);
    }
    static string DisclosurePanel(const string& title,const string& body,bool opened=false) {
        return "<details class=\"atlas-skill pulse-detail\""s+(opened?" open":"")+"><summary>"+title+"</summary>"+body+"</details>";
    }
    string MissingPetData() const {
        return "<p class=rate-aside>"+say("这份资料暂未同步。可先查阅奇波图鉴。","這份資料暫未同步。可先查閱奇波圖鑑。",
            "この資料はまだ同期されていません。キボ図鑑もご覧ください。")+" "+
            Choice(AtlasUrl(f,"kibo"),Label("kibo")+" →",false)+"</p>";
    }
#include "atlas_growth_view.inc"
#include "atlas_breeding_view.inc"
