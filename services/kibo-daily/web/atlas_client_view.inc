    string ClientTitle() const {return say("开服与设备","開服與裝置","配信地域と動作環境");}
    string ClientDesk() const {
        namespace cd=web::client;
        auto v=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::devices);
        const int client=v[cd::Publisher]?v[cd::Publisher]:f.region=="jp"?cd::Japan:f.region=="cn"?cd::Mainland:cd::Other;
        v[cd::Publisher]=client;
        const int kind=v[cd::Hardware];
        const bool pc=kind==cd::PC,phone=kind==cd::Phone,kr=client==cd::Korea,jp=client==cd::Japan;
        const string regions[]{
            "",say("中国大陆","中國大陸","中国大陸"),say("日本","日本","日本"),say("韩国","韓國","韓国"),
            say("港澳台","港澳台","台湾・香港・マカオ"),say("东南亚","東南亞","東南アジア"),
            say("美国与加拿大","美國與加拿大","米国・カナダ"),say("欧洲","歐洲","ヨーロッパ"),say("其他地区","其他地區","その他")};
        const string types[]{"","Windows","Android","iOS","PlayStation 5"};
        const string products[]{"","Manjuu · 简体中文","Yostar · 日本語","Nexon · 한국어","JIMI · 繁體中文"};
        string out="<section id=device><h2>"+ClientTitle()+"</h2><nav class=atlas-links>";
        for (int i=1;i<=cd::Other;++i) {
            auto dest=v;dest[cd::Publisher]=i;
            out+=Choice(DraftURL("device",dest,"device"),regions[i],client==i);
        }
        out+="</nav><nav class=atlas-links>";
        for (int i=1;i<=cd::Console;++i) {
            auto dest=toolbox::Initial(toolbox::devices);
            dest[cd::Publisher]=client;dest[cd::Hardware]=i;
            out+=Choice(DraftURL("device",dest,"device"),types[i],i==kind);
        }
        out+="</nav><section class=client-report id=compatibility><h3>"+regions[client]+" · "+types[kind]+"</h3>";
        if (client<=cd::Traditional) out+="<p>"+products[client]+"</p>";
        if (client>cd::Traditional || kind==cd::Console) {
            out+="<p>"+(kind==cd::Console?say(
                "现有发行资料未确认该区 PS5 版本可用。可切换上方平台查看电脑或手机。",
                "現有發行資料未確認該區 PS5 版本可用。可切換上方平台查看電腦或手機。",
                "この地域で PS5 版の配信は確認できません。上から PC やスマートフォンを選択できます。"):
                say("这份开服资料没有确认当地客户端的开放时间。请按账号所属地区核对，客户端之间的进度与兑换码分开。",
                    "這份開服資料沒有確認當地客戶端的開放時間。請按帳號所屬地區核對，客戶端之間的進度與兌換碼分開。",
                    "この地域での配信時期はこの資料では未確認です。アカウントの地域を確認してください。引き継ぎやコードは地域ごとに異なります。"))+
                "</p></section><small>Azur Promilia Codes · "+say("首发资料","首發資料","リリース時の情報")+"</small></section>";
            return out;
        }
        auto limits=cd::Reference(client,kind);
        auto origin=jp?"dex":kr?"meta":"apcodes";
        auto path=jp?cd::Article:kr?cd::Korean:cd::Specifications;
        if (data.matches && data.matches->sources.guides) {
            if (auto* g=data.matches->sources.guides->Find(origin,path);g && cd::Shape(client,*g)) {
                int api=limits.graphicsApi;
                limits=cd::Read(g->sheets.front(),kind);limits.graphicsApi=api;
            }
        }
        const auto assessment=cd::Check(limits,v);
        const auto unknown=say("未填写","未填寫","未入力");
        const auto enough=say("满足","符合","適合");
        const string ratings[]{unknown,say("低于要求","低於要求","不足"),
            say("达到最低","達到最低","必要環境"),say("达到推荐","達到建議","推奨環境")};
        using Items=ListByName;
        const auto lower=say("低于下列配置","低於下列配置","以下の基準未満");
        const auto os=pc?"Windows 10 · 64-bit":phone?"iOS 15":"Android 10";
        const auto processor=pc?"Core i5-9400F":phone?"iPhone 12 Pro":kr?"Galaxy S20":"Snapdragon 855 / Dimensity 1000+ / Kirin 990";
        const auto standard=pc?"Core i7-10700K":phone?"iPhone 13 Pro":kr?"Galaxy S22+":"Snapdragon 8 Gen 1 / Dimensity 9000+";
        auto gb=[](int n){return to_string(n)+" GB";};
        string checks,controls;
        auto describe=[&](int i,const string& label,const string& goal,const string& selected,int gap=0,bool fixed=false) {
            auto mark=assessment.checks[i];
            string status=mark==cd::Recommended && fixed?enough:ratings[mark];
            if (gap>0) status=say("还差 ","還差 ","不足 ")+gb(gap);
            checks+="<div data-match="+to_string(int(mark))+"><dt>"+label+"</dt><dd>"+goal;
            if (v[cd::Submit]) checks+="<small>"+(selected.empty()?unknown:selected)+" · <strong>"+status+"</strong></small>";
            checks+="</dd></div>";
        };
        auto pick=[&](int i,const string& label,const string& goal,Items items,bool fixed=false) {
            auto p=std::find_if(items.begin(),items.end(),[&](auto& x){return x.second==v[i];});
            describe(i,label,goal,p==items.end()?""s:p->first,0,fixed);
            controls+=DraftSelect(toolbox::devices[i].key,v[i],label,items,unknown);
        };
        const auto orBetter=say(" 或以上"," 或以上"," 以上");
        const auto base=say("最低","最低","必要");
        const auto next=say("推荐","建議","推奨");
        const auto boundary=say(" 或同档"," 或同級"," 相当");
        pick(cd::Operating,say("系统","系統","OS"),os+orBetter,
             {{pc?say("旧版、32 位或其他系统","舊版、32 位或其他系統","旧版・32bit・他のOS"):lower,1},{os+orBetter,2}},true);
        pick(cd::Processor,pc?"CPU":phone?say("机型","機型","機種"):say("机型或芯片","機型或晶片","機種・SoC"),
            base+" "+processor+" · "+next+" "+standard,{{lower,1},{processor+boundary,2},{standard+orBetter,3}});
        if (pc) {
            pick(cd::Graphics,say("显卡","顯示卡","GPU"),base+" GTX 1060 · "+next+" RTX 2060",
                {{lower,1},{"GTX 1060"+boundary,2},{"RTX 2060"+orBetter,3}});
            pick(cd::Direct,"DirectX",(kr?"11.0":"11.1")+orBetter,
                {{"< 11.0",1},{"11.0",2},{"11.1"+orBetter,3}},true);
        }
        auto amount=[&](int i,string label,int low,int high,int gap) {
            auto goal=gb(low)+orBetter;
            if (high>low) goal+=" · "+next+" "+gb(high);
            describe(i,label,goal,v[i]?gb(v[i]):""s,gap,high==low);
            controls+=ToolField(v,i,label+" (GB)",toolbox::devices);
        };
        if (limits.ram) amount(cd::Memory,say("内存","記憶體","メモリ"),limits.ram,limits.preferred,assessment.extraMemory);
        amount(cd::Space,say("剩余空间","可用空間","空き容量"),limits.disk,limits.disk,assessment.extraSpace);
        if (v[cd::Submit]) {
            out+="<p class=client-result data-match="+to_string(int(assessment.overall))+"><strong>"+
                (assessment.overall?ratings[assessment.overall]:say("还需补充配置","還需補充規格","未入力の項目があります"))+
                "</strong> · "+say("按选填参数逐项核对","按所選規格逐項核對","入力した項目ごとの判定")+"</p>";
        }
        out+="<dl class=client-list>"+checks+"</dl><p class=atlas-meta>";
        if (kr) out+=say("韩服预留空间按 MetaHub 的安装说明。","韓服預留空間依 MetaHub 安裝說明。","韓国版の空き容量は MetaHub の案内によります。");
        else if (jp) out+=say("日服以 Yostar 预下载说明为准。","日服以 Yostar 預先下載說明為準。","日本版は Yostar の事前ダウンロード時の情報です。");
        else out+=say("本区专用配置未独立核实，暂用通用首发规格。空间按整 GB 向上取到超过参考值。","此區規格未獨立核實，暫用通用首發規格。空間以整 GB 取高於參考值的數字。","この地域の個別仕様は未確認です。共通リリース情報を使用し、空き容量は基準を超える整数 GB で表します。");
        if (pc) out+=" "+say("建议安装在固态硬盘。","建議安裝於固態硬碟。","SSD へのインストールを推奨。");
        out+=" "+say("以当前安装器提示为准。","以目前安裝程式提示為準。","最新のインストーラーでも確認してください。")+
            " · "+(jp?"PromiliaDex":kr?"MetaHub":pc?"Azur Promilia Codes":"Azur Promilia Codes · PromiliaDex")+"</p></section>";
        auto dest=toolbox::Initial(toolbox::devices);
        dest[cd::Publisher]=client;dest[cd::Hardware]=kind;
        out+="<form method=get action=\"/atlas#compatibility\" class=tool-form>"+ToolInputs("device")+
            Hidden("client",to_string(client))+Hidden("platform",to_string(kind))+Hidden("check","1")+
            "<fieldset><legend>"+say("我的设备","我的裝置","使用する端末")+"</legend><p>"+
            say("按档位手动选择，数字填 0 表示未知。选择会写入本次查询网址，站点不读取设备信息。",
                "手動選擇規格，數字填 0 代表未知。選擇會寫入本次查詢網址，網站不讀取裝置資訊。",
                "手動で選択してください。数値の 0 は不明扱いです。選択内容は検索 URL に入ります。機器の情報は読み取りません。")+
            "</p><div>"+controls+"</div></fieldset><div><button type=submit>"+
            say("检查配置","檢查規格","動作環境を確認")+"</button>"+
            Choice(DraftURL("device",dest,"device"),say("清空","清除","クリア"),false)+"</div></form>";
        if (client==cd::Traditional) out+="<nav class=atlas-links>"+Choice(IslandURL(1),IslandTitle()+" →",false)+"</nav>";
        out+="<nav class=atlas-links>"+Choice(AtlasUrl(f,"codes"),Label("codes"),false)+
            Choice(ToolAddress("routine"),RoutineTitle(),false)+Choice(ToolAddress("names"),LookupTitle(),false)+
            "</nav><p class=atlas-meta>"+say("地区与运营信息","地區與營運資訊","配信地域と運営会社")+
            " · Azur Promilia Codes</p></section>";
        return out;
    }
