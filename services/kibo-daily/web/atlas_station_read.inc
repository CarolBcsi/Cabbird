inline bool StationFields(const Note& n) {
    if (n.id || !n.image.empty() || n.fields.size()<=station::Categories ||
        n.fields.size()>station::Categories+station::Facilities) return false;
    std::set<int> initial;
    for (std::size_t i=0;i<n.fields.size();++i) {
        auto [key,value]=n.fields[i];
        if (i<station::Categories) {
            if (key!="job"+std::to_string(i+1) || value!=station::roles[i].ja) return false;
        } else {
            int col=station::Count(value,int(station::Categories));
            if (col<=0 || key!="slot"+std::to_string(i-station::Categories+1) || !initial.insert(col).second) return false;
        }
    }
    return true;
}
inline bool ReadStation(const Feed& f,View raw,Edition& out) {
    if (raw.find("<html lang=\"ja\"")==View::npos || raw.find("最大200体")==View::npos ||
        raw.find("最優先")==View::npos || raw.find("後回し")==View::npos) return false;
    Note n;n.title=TextOnly(Between(raw,"<h1>","</h1>"));
    auto choices=Between(raw,"作業<select>","</select>");
    View options=choices;
    std::set<std::size_t> seen;
    while (options.find("<option")!=View::npos) {
        auto label=TextOnly(Block(options,"<option","</option>"));
        std::size_t pos=0;
        while (pos<station::Categories && station::roles[pos].ja!=label) ++pos;
        if (pos==station::Categories || !seen.insert(pos).second) return false;
    }
    if (seen.size()!=station::Categories) return false;
    for (auto i:seen)n.fields.emplace_back("job"+std::to_string(i+1),Text(station::roles[i].ja));
    int count=0;
    auto limit="max=\""+std::to_string(station::Capacity)+"\"";
    while (raw.find("作業<select>")!=View::npos) {
        auto entry=Block(raw,"作業<select>","</button>");
        if (entry.empty() || entry.find(limit)==View::npos || count>=int(station::Facilities)) return false;
        auto select=entry.substr(0,entry.find("</select>"));
        auto chosen=Between(select,"<option selected=\"\">","</option>");
        std::size_t pos=0;
        while (pos<station::Categories && station::roles[pos].ja!=chosen) ++pos;
        if (pos==station::Categories) return false;
        n.fields.emplace_back("slot"+std::to_string(++count),std::to_string(pos+1));
    }
    return StationFields(n) && Add(f,out,"/"+Text(f.path),std::move(n));
}
