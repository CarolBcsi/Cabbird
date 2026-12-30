// Hub identifies the nine elements by slug, in a different order from
// the battle tables. Validate both axes independently before converting IDs.
inline bool MarksValid(int section,const Note& note) {
    if (note.fields.size()!=marks::list.size() || note.id!=0 || !note.image.empty()) return false;
    std::set<View> seen;
    for (std::size_t i=0;i<marks::list.size();++i) {
        auto& [key,value]=note.fields[i];
        if (key!=marks::list[i].key) return false;
        if (section==4) {
            if (value.size()!=9 || value.find_first_not_of("+=-")!=Text::npos ||
                value.find('+')==Text::npos || value.find('=')==Text::npos) return false;
        } else if (value.empty() || value.size()>50 || !seen.emplace(value).second ||
            value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ -")!=Text::npos) return false;
    }
    return true;
}
inline bool Add(const Feed& feed,Edition& out,View url,Note note);
inline bool MarkPage(const Feed& feed,View body,Edition& out) {
    int part=MarkTool(feed);
    auto language=marks::locales[part%4];
    if (body.find("<html lang='"+Text(language)+"'")==View::npos &&
        body.find("<html lang=\""+Text(language)+"\"")==View::npos) return false;
    Note n;
    static constexpr View titles[]{"元素印记与超限","元素印記與超限","元素刻印とEX","Elemental marks","九元素攻守相性"};
    n.title=titles[part];
    if (part==4) {
        auto matrix=Between(body,"<table class=\"pt-matrix\"","</table>");
        auto heads=Between(matrix,"<thead>","</thead>");
        View axis=heads;
        for (auto& el:marks::list) {
            auto pos=axis.find("data-el=\"");
            if (pos==View::npos) return false;
            axis.remove_prefix(pos+9);
            if (axis.substr(0,axis.find('"'))!=el.key) return false;
        }
        if (axis.find("data-el=\"")!=View::npos) return false;
        auto data=Between(matrix,"<tbody>","</tbody>");
        View grid=data;
        for (auto& el:marks::list) {
            auto end=grid.find("</tr>");
            if (end==View::npos) return false;
            auto row=grid.substr(0,end);
            grid.remove_prefix(end+5);
            if (Between(row,"data-el=\"","\"")!=el.key) return false;
            Text line;
            constexpr View prefix="data-relation=\"";
            while (auto at=row.find(prefix)+1) {
                row.remove_prefix(at-1+prefix.size());
                auto tag=row.substr(0,row.find('"'));
                if (tag=="strong") line+='+';
                else if (tag=="neutral") line+='=';
                else if (tag=="weak") line+='-';
                else return false;
            }
            n.fields.emplace_back(el.key,line);
        }
        if (!Trim(grid).empty()) return false;
    } else {
        for (auto& el:marks::list) {
            auto attr="<button type=\"button\" data-el=\""+Text(el.key)+"\" data-tag=\"";
            auto r=body.find(attr);
            if (r==View::npos || body.find(attr,r+1)!=View::npos) return false;
            auto fields=body.substr(r+attr.size());
            auto end=fields.find('>');
            if (end==View::npos) return false;
            fields=fields.substr(0,end);
            if (Between(fields,"data-hold=\"","\"").empty() || Between(fields,"data-trigger=\"","\"").empty()) return false;
            n.fields.emplace_back(el.key,fields.substr(0,fields.find('"')));
        }
    }
    return Add(feed,out,Address(feed),std::move(n));
}
