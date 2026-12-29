
    string Content() const {
        if (f.book=="field") return Fields();
        if (f.book=="codes") return web::codes::Render(data.codes,f.region,language,f.q);
        if (f.book=="guides") return "<div id=sources>"+Sources(true)+"</div>";
        if (f.book=="kibo") return Pets();
        if (f.book=="hero" || f.book=="anima") return Heroes(f.book=="anima");
        if (f.book=="achieve") return Badges();
        auto k=Kind(f.book);
        if (k!=library::Count) return BookRows(k);
        if (f.book!="all" || f.entry || !f.reference.empty()) return Empty();
        auto out=Pets()+Heroes(false)+Heroes(true);
        for (auto topic : {library::Egg,library::Talent,library::Factor,library::Item,library::Gear})
            out+=BookRows(topic);
        out+=Badges();
        return out.empty() ? Empty() : out;
    }
    string Render() const {
        auto view=Masthead(f,false)+"<section id=view class=atlas>"+Menu()+"<div id=entries>";
        if (f.entry || !f.reference.empty()) {
            auto list=f;
            list.reference.clear();
            view+="<nav class=atlas-return>"+Choice(AtlasUrl(list,list.book,0,true),
                "← "+Label(f.book)+say("列表","列表","一覧"),false)+"</nav>";
        }
        if (lang==1 && f.book!="codes") view+="<p class=atlas-meta>採用繁中攻略原名。未收錄的欄位由簡體資料轉寫，可能與遊戲用詞不同。</p>";
        if (f.book!="codes" && f.book!="guides" && f.book!="field" &&
            (f.region=="global" || (lang<2 && f.region=="jp") || (lang==2 && f.region=="cn")))
            view+="<p class=atlas-meta>"+Realm(f)+" · "+say("统计仍属所选服区。其他版本的养成资料仅供对照。",
                "統計仍屬所選伺服器。其他版本的培養資料僅供比對。","集計は選択したサーバーのままです。他の版の育成値は参考情報です。")+"</p>";
        view+=Content()+"</div>";
        if (f.book!="guides") view+=Sources();
        return view+"</section>"+ArticleEnd(f);
    }
};
} // namespace

std::string RenderAtlas(const Filter& filter) {
    static const web::Directory empty;
    return AtlasView(filter,filter.directory ? *filter.directory : empty).Render();
}
