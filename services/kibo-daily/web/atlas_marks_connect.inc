// Notes are keyed by owner, language and path. Only exact labels in
// publisher columns are evidence of giving or spending a mark.
inline void MarkIndex(Matches& m) {
    auto& out=m.elements;
    for (auto& link:m.links) {
        if (!link.note) continue;
        auto site=link.site->key;
        View path=link.page->path;
        if (site=="hub") {
            int part=marks::Section(path);
            if (part<0 || link.note->fields.size()!=marks::list.size()) continue;
            for (std::size_t i=0;i<marks::list.size();++i) {
                auto id=marks::list[i].id;
                auto& value=link.note->fields[i].second;
                if (part<4) out.terms[part][id]=value;
                else if (value.size()==marks::list.size()) for (std::size_t n=0;n<value.size();++n)
                    out.relations[id][marks::list[n].id]=value[n]=='+'?1:value[n]=='-'?-1:0;
            }
        }
        if (site=="archive" && path.starts_with("pet/")) {
            int id=Number(path.substr(4));
            if (!m.Get("kibo",id)) continue;
            for (auto& [field,text]:link.note->fields) if (field=="获得印记" || field=="消耗印记")
                for (auto& el:marks::list) if (text==el.cn) {
                    (field=="获得印记"?out.companions:out.spenders)[el.id].insert(id);
                    out.marksByMember[id].insert(el.id);
                }
        }
        if (site!="hohzuki" || path!="azurpromilia-team-by-engraving/") continue;
        View header;
        for (auto& [field,text]:link.note->fields) {
            if (field=="columns") header=text;
            if (field!="row") continue;
            View a=text;
            auto x=a.find('|'),y=a.rfind('|');
            if (x==View::npos || x==y) continue;
            auto first=Trim(a.substr(0,x)),second=Trim(a.substr(x+1,y-x-1)),third=Trim(a.substr(y+1));
            if (header=="刻印|出すキャラ|使うキャラ") {
                for (auto& el:marks::list) if (first==el.ja) {
                    auto collect=[&](View names,auto& group) {
                        LabTokens(m,names,"キャラ",[&](View,const Object* obj,View){
                            if (!obj || obj->book!="hero") return;
                            group[el.id].insert(obj->id);
                            out.marksByMember[obj->id].insert(el.id);
                        });
                    };
                    collect(second,out.providers);
                    collect(third,out.consumers);
                }
            }
            if (header=="キャラ|出す刻印|使う刻印") {
                auto name=first.substr(0,first.find(" · "));
                for (auto& [_,obj]:m.objects) if (obj.book=="hero" && obj.name[2]==name) {
                    if (second=="直前と同じ") out.repeated.insert(obj.id);
                    auto tip=third.find(" · ");
                    if (tip!=View::npos) out.caveats[obj.id]=Trim(third.substr(tip+4));
                }
            }
        }
    }
}
