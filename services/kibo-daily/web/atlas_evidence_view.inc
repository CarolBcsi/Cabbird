    string GameLabel(const web::evidence::Edition& game) const {
        using Ch=web::evidence::Channel;
        string text=game.region=="cn"?say("国服","國服","中国版"):game.region=="jp"?say("日服","日服","日本版"):
            game.region=="global"?say("国际服","國際服","グローバル版"):""s;
        auto add=[&](const string& word){ if (!text.empty()) text+=" · "; text+=word; };
        if (game.channel==Ch::Public && game.region.empty()) add(say("公开服","公開服","一般公開版"));
        if (game.channel==Ch::Test) add(say("测试服","測試服","テスト版")+
            (game.testRound?" CBT"+to_string(game.testRound):""s));
        if (game.historical) add(say("更新前","更新前","更新前"));
        if (!game.client.empty() && !game.resource)
            add((game.client.front()=='v'?""s:"v"s)+Escape(game.client));
        if (game.resource) add(say("资源","資源","リソース")+" "+to_string(game.resource));
        return text;
    }
    string SelectionReason(web::evidence::Reason reason) const {
        using R=web::evidence::Reason;
        if (reason==R::Newer) return say("同服版本较新","同服版本較新","同じサーバーの新しい版");
        if (reason==R::FirstParty) return say("官方已公开","官方已公開","公式発表に準拠");
        if (reason==R::Public) return say("公开服资料优先","公開服資料優先","一般公開版を優先");
        if (reason==R::Supported) return say("独立来源多数一致","獨立來源多數一致","複数の出典で過半数が一致");
        if (reason==R::Agreed) return say("数值一致","數值一致","数値が一致");
        if (reason==R::Only) return say("单一来源","單一來源","単一の資料");
        return say("主值待核","主值待核","採用値は確認中");
    }
    int CheckedBuild() const {
        return std::max({vitals::archive::release,data.panels.resource,data.matches?data.matches->cnResource:0});
    }
    string PanelSource(int id,const vitals::Panel* panel) const {
        if (panel!=data.panels.Find(id))
            return say("核验存档","核驗存檔","確認済みの記録")+" · 2026-12-30";
        auto it=data.panels.rows.find(id);
        if (it==data.panels.rows.end() || !it->second.checked) return {};
        return it->second.retry?say("上次核验","上次核驗","前回の確認値"):say("在线核验","線上核驗","オンライン確認済み");
    }
    string CheckedPanel(int id,int level,bool trial) const {
        auto* p=vitals::Reference(data.panels,id);
        if (!p || p->levels.empty()) return {};
        const auto high=int(p->levels.size());
        if (level>high && trial) return {};
        const int lv=trial?level:high;
        auto label=say("基础属性","基礎屬性","基礎ステータス")+" · Lv. "+to_string(lv);
        string out="<details class=\"atlas-skill base-codex\""+(trial?""s:" open"s)+"><summary>"+label+" · "+
            GameLabel(p->game)+" · "+PanelSource(id,p)+"</summary>";
        if (p->game.resource<CheckedBuild()) out+="<p class=atlas-meta>"+
            say("已发现较新资源，这份面板待复核。","已發現較新資源，這份面板待複核。","新しいリソースを検出しました。この表は再確認中です。")+"</p>";
        out+="<dl class=iv-baseline>";
        for (int i=0;i<vitals::Stats;++i) {
            auto value=p->levels[lv-1][i];
            out+="<div><dt>"+VitalStat(i)+"</dt><dd>"+vitals::Print(value,i==vitals::Critical || i==vitals::Stats-1)+"</dd></div>";
        }
        out+="</dl><p class=atlas-meta>"+Credit(say("星原档案室","星原檔案室","星原档案室"))+" · "+
            say("未加潜能，整数按档案室截取。","未加潛能，整數依檔案室捨去小數。","潜在能力なし。整数の端数は資料に合わせて切り捨て。")+"</p>";
        if (!trial && VitalAvailable(id)) {
            out+="<nav class=atlas-links>";
            for (int n:{1,30,60,high}) {
                auto v=toolbox::Initial(toolbox::potential);v[0]=id;v[1]=v[2]=n;
                out+=Choice(DraftURL("iv",v,"judge"),"Lv. "+to_string(n)+" · "+VitalTitle(),false);
            }
            out+="</nav>";
        }
        return out+"</details>";
    }
    string VitalEvidence(const CombatFields& v,const vitals::Data& d,const vitals::Comparison& r,bool selected) const {
        const auto* panel=vitals::Reference(data.panels,v[0]);
        const string jp="アズプロ.com",dex="PromiliaDex";
        bool manual=v[3]!=2 && !r.choice.Consensus(),missing=manual && v[3]!=int(selected);
        auto action=manual?say("手动试算","手動試算","手動選択"):
            r.choice.value<0?say("暂用","暫用","仮の計算"):
            r.choice.reference?say("参考","參考","参考"):say("自动采用","自動採用","自動選択");
        if (missing) action=say("所选模板缺失，暂用","所選範本缺失，暫用","選んだ資料がないため仮採用");
        auto chosen=selected?dex:jp;
        string result="<div class=iv-evidence data-basis="+to_string(int(selected))+"><p><strong>"+action+" · "+chosen+"</strong>";
        if (!manual) result+=" <span>"+SelectionReason(r.choice.reason)+"</span>";
        else {
            auto automatic=v;automatic[3]=2;
            result+=" "+Choice(DraftURL("iv",automatic,"judge"),say("恢复自动","恢復自動","自動に戻す"),false);
        }
        result+="</p>";
        if (r.choice.Consensus()) {
            result+="<p class=iv-majority>"+to_string(r.choice.agreed)+" / "+to_string(r.choice.families)+
                say(" 个独立来源一致。已排除异常值，旧链接指定的来源不影响结果。",
                    " 個獨立來源一致。已排除異常值，舊連結指定的來源不影響結果。",
                    " の独立した出典で一致しました。異なる数値は以前のリンクでも計算に使いません。")+"</p>";
        }
        if (r.choice.reference || r.choice.value<0)
            result+="<p>"+say("未能确定本服当前数值，试算仅供参考。","未能確定本服目前數值，試算僅供參考。","選択サーバーの現行値は未確認です。計算結果は参考値です。")+"</p>";
        if (r.split) result+="<p>"+say("PromiliaDex 各语言资料有差异，分歧未消除时不参与多数判定。","PromiliaDex 各語言資料有差異，分歧未消除時不參與多數判定。",
            "PromiliaDex の言語別データに差があります。不一致の間は多数決の票に含めません。")+"</p>";
        if (panel) {
            auto agree=r.matchA && r.matchB?say("两套模板","兩套範本","両方の基礎値"):r.matchA?jp:r.matchB?dex:""s;
            result+="<p class=iv-proof>"+say("星原档案室","星原檔案室","星原档案室")+" · "+GameLabel(panel->game)+" · "+PanelSource(v[0],panel)+" · ";
            if (agree.empty()) result+=say("基础属性未能完整对上，保留差异待核。","基礎屬性未能完整對上，保留差異待核。",
                "基礎値に完全一致する資料がありません。");
            else result+="Lv. 1–"+to_string(panel->levels.size())+say(" 的七项基础值与"," 的七項基礎值與"," の基礎値 7 項目は ")+agree+
                say("相符。","相符。"," と一致。");
            if (!r.current) result+=" "+say("有较新版本待核。","有較新版本待核。","新版は確認中です。");
            result+="</p>";
        }
        result+="<p class=atlas-meta>"+say("等级曲线","等級曲線","成長曲線")+" · "+jp+" "+Escape(d.revision)+" · "+
            say("日版资料","日版資料","日本版データ")+" "+Escape(d.stamp);
        if (r.source) {
            auto text=GameLabel(r.source->game);
            result+="　"+dex+" · "+(text.empty()?say("版本未标明","版本未標明","版の記載なし"):text);
        }
        result+="</p></div>";
        return result+CheckedPanel(v[0],v[1],true);
    }
