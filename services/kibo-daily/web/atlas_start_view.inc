    string StartTitle() const {return say("开局取舍","開局取捨","序盤の進め方");}
    string StartDesk() const {
        auto v=f.plan.mode=="start" && f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::startPlan);
        auto minute=say("分钟","分鐘","分");
        string out="<section class=working-desk id=start><h2>"+StartTitle()+"</h2><p>"+
            say("先看当前进度和本服实际可领取的奖励。邮箱固定赠送和观测随机获得分开考虑。",
                "先看目前進度和本服實際可領取的獎勵。信箱固定贈送和觀測隨機取得分開考慮。",
                "進行度と現在のサーバーで受け取れる報酬を確認します。メールの固定報酬とガチャの結果を分けて考えます。")+
            "</p><form class=\"tool-form work-form\" method=get action=\"/atlas#decision\">"+ToolInputs("start")+
            "<div class=bench-settings>"+DraftSelect("progress",v[0],say("进度","進度","進行度"),
                {{say("还在序章","仍在序章","序章の途中"),1},{say("已解锁邮箱，尚未检查","已解鎖信箱，尚未查看","メール解放後・未確認"),2},
                {say("已确认可领奖励","已確認可領獎勵","報酬を確認済み"),3},{say("已投入时间培养","已投入時間培養","育成を進めた"),4}},{},false)+
            DraftSelect("aim",v[1],say("最想获得","最想獲得","目的"),
                {{say("指定角色","指定角色","特定のキャラ"),1},{say("顺利开荒","順利開荒","序盤を安定させたい"),2},
                {say("尚未决定","尚未決定","まだ決めていない"),3}},{},false)+
            DraftSelect("available",v[2],say("目标的获得方式","目標的取得方式","入手方法"),
                {{say("还没确认","尚未確認","未確認"),0},{say("已持有或可直接领取","已持有或可直接領取","入手済み・確定報酬"),1},
                {say("当前卡池可抽取","目前卡池可抽取","現在のガチャ対象"),2},{say("当前无法获得","目前無法取得","現在は対象外"),3}},{},false)+
            ToolField(v,3,say("每轮耗时","每輪耗時","1 周の所要時間")+" · "+minute,toolbox::startPlan)+
            ToolField(v,4,say("可用时间","可用時間","使える時間")+" · "+minute,toolbox::startPlan)+
            ToolField(v,5,say("每轮可抽","每輪可抽","1 周のガチャ回数"),toolbox::startPlan)+
            "</div><div class=bench-actions><button type=submit>"+say("比较选择","比較選擇","比較する")+"</button>"+
            Choice(ToolAddress("rating"),RatingTitle(),false)+"</div></form>";
        int rounds=v[4]/v[3];
        string title,desc;
        if (v[0]<=2) {
            title=say("先检查本服邮箱","先查看本服信箱","先にメールを確認");
            desc=say("完成序章后，核对奖励期限和领取条件。已过期的预约奖励暂不计入。","完成序章後，核對獎勵期限和領取條件。已過期的預約獎勵暫不計入。","序章後に配布期限と条件を確認しましょう。終了済みの事前登録特典は含めません。");
        } else if (v[1]!=1 || v[2]==1) {
            title=say("保留当前进度","保留目前進度","今の進行を継続");
            desc=say("先围绕已有角色配队，再根据缺少的位置决定下一步。固定奖励不随抽取结果改变。","先圍繞已有角色配隊，再依缺少的位置決定下一步。固定獎勵不隨抽取結果改變。","手持ちで編成し、足りない役割を確認しましょう。固定報酬は抽選結果で変わりません。");
        } else if (v[2]==0 || v[2]==3) {
            title=say("先核对卡池","先核對卡池","排出対象を確認");
            desc=say("目标未列在当期卡池时，重复开局也无法抽到。可先按下一期准备资源。","目標未列在當期卡池時，重複開局也無法抽到。可先為下一期準備資源。","排出対象になければやり直しても入手できません。次回に備えて資源を確認しましょう。");
        } else if (v[0]==4 || !rounds || !v[5]) {
            title=say("优先保留现有养成","優先保留現有養成","育成状況を優先");
            desc=say("已有养成或本轮没有足够机会时，先算当前进度距离保底还差多少。","已有養成或本輪沒有足夠機會時，先算目前進度距離保底還差多少。","育成が進んでいるか時間が限られる場合、今の天井までの残りを確認しましょう。");
        } else {
            title=say("按单轮比较时间成本","按單輪比較時間成本","1 周単位で時間を比較");
            desc=say("仅以目标在池、暂无养成投入为前提。用单轮抽数试算一次，再和保留进度的预算比较。","僅以目標在池、暫無養成投入為前提。用單輪抽數試算一次，再和保留進度的預算比較。","対象キャラの排出期間中で育成前の場合です。1 周分の回数で試算し、継続時の予算と比較してください。");
        }
        auto trial=toolbox::Initial(toolbox::observing);
        trial[3]=v[5];
        out+="<h3 id=decision>"+title+"</h3><p>"+desc+"</p><dl class=\"atlas-facts blend-tally\">"+
            Summary(say("完整轮数","完整輪數","可能な周回数"),to_string(rounds))+
            Summary(say("合计耗时","合計耗時","合計時間"),to_string(rounds*v[3])+" "+minute)+
            Summary(say("剩余时间","剩餘時間","残り時間"),to_string(v[4]%v[3])+" "+minute)+"</dl><nav class=atlas-links>"+
            Choice(ToolAddress(),say("现有观测预算","現有觀測預算","現在のガチャ予算"),false)+Choice(ToolAddress("squad"),SquadName(),false);
        if (v[5]) out+=Choice(DraftURL("observe",trial,"forecast"),ObserveTitle()+" · ×"+to_string(v[5]),false);
        return out+"</nav><p class=atlas-meta>"+say("每轮按独立进度估算，保底不跨账号相加。耗时可按实测调整，计算不更改账号。",
            "每輪按獨立進度估算，保底不跨帳號相加。耗時可按實測調整，計算不變更帳號。",
            "各周は独立し、天井はアカウント間で合算しません。所要時間は変更できます。アカウントへの操作は行いません。")+
            " <small class=source-credit>Azur Promilia Codes</small></p></section>";
    }
