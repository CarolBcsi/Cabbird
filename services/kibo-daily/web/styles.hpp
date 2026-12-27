#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace kibo::web {

inline constexpr std::string_view styles = R"css(
:root {
  --winter:linear-gradient(112deg,#edf7ff,#d0e4ff,#fbe8f9); --sky:none; --paper:none;
  --ink:#203655; --muted:#526982; --line:#d9e5ee; --link:#185da3; --blue:#2267ad;
  --paperwhite:#fffffff7; --shadow:0 7px 28px #345b8b0d,0 2px 6px #345b8b05;
  font:16px/1.55 "Segoe UI","PingFang SC","Microsoft YaHei",sans-serif;
  font-variant-numeric:tabular-nums; color:var(--ink); background:#eef5fb;
}
* { box-sizing:border-box }
body,h1,h2,h3,p,fieldset,legend { margin:0 }
body { background:linear-gradient(180deg,#f2f8ff00 100px,#eef5fb 780px,#edf5f9 85%,#f5fbff),
  var(--sky) center top/auto max(44vw,760px) no-repeat }
main { display:grid; grid-template-columns:minmax(0,1fr); gap:18px }
.wrap { width:min(1232px,94%); margin-inline:auto }
:is(img,.guide-pet) { object-fit:contain; vertical-align:middle; max-width:100% }
svg { display:block }
a { color:inherit; text-decoration:none }
button,a,summary,select,label[for] { touch-action:manipulation; cursor:pointer }
a:hover,summary:hover { color:var(--link); text-decoration:underline; text-underline-offset:4px }
a:focus-visible,input:focus-visible,summary:focus-visible,button:focus-visible,select:focus-visible,
.trait-tabs input:focus-visible+label { outline:3px solid #175da6; outline-offset:3px }
:target { scroll-margin-top:12px }
:where(h1,h2,h3,td,th,p,span,strong,b) { overflow-wrap:anywhere }
h2 { font-size:1.24rem; line-height:1.35 }
h3 { font-size:1rem }
small { font-weight:500; font-size:.85rem; color:var(--muted) }
.text-link,footer a,.tile-actions a,summary { font-weight:600; color:var(--link) }
.skip,.sr,.trait-tabs input { position:absolute; width:1px; height:1px; overflow:hidden; clip-path:inset(50%) }
.skip:focus { z-index:10; width:auto; height:auto; clip-path:none; padding:12px; background:white }
header { background:#ffffffde; border-bottom:1px solid #d5e3f3 }
.topbar,.brand,nav,footer>.wrap,.legend,.scope,.panel-title,.context,.readings,.tile-actions,
.trait-scope,.grade-link,.pool,.match,.unlock { display:flex; align-items:center; gap:12px; flex-wrap:wrap }
.topbar { min-height:64px; justify-content:space-between }
.demo-link { display:inline-flex; align-items:center; justify-content:center; min-height:42px; padding:8px 15px;
  background:#e8f4ff; border:1px solid #b8d8f3; border-radius:24px; font-size:.9rem; font-weight:650; color:#1c5587 }
.demo-link:hover { color:#fff; background:#225b97; text-decoration:none }
.demo-label { position:sticky; top:0; z-index:9; box-shadow:0 3px 16px #cf920d1a;
  justify-self:center; max-width:100%; padding:6px 18px; text-align:center; border-radius:0 0 15px 15px;
  font-weight:650; color:#754109; font-size:.87rem; background:#fff0cd; border:1px solid #e7c890 }
.example :target { scroll-margin-top:56px }
.example .hero { margin-top:0 }
@media(max-width:780px) {
  .topbar nav { order:3; flex-basis:100% }
  .topbar { padding-block:9px; gap:4px }
  .demo-link { font-size:.83rem; padding-inline:10px }
}
.elem-tag { display:inline-block; border-radius:5px; background:#e9f3ff; color:#234e7d; padding:0 4px }
.guide-pet { display:inline-block; width:var(--size); height:var(--size); background:center/contain no-repeat }
.brand { font-size:1.15rem; font-weight:750; gap:9px; letter-spacing:.06em }
.topbar nav { gap:clamp(10px,2.5vw,38px); font-size:.94rem; font-weight:600 }
.topbar nav a,footer a,.text-link,.tile-actions a { display:inline-flex; align-items:center; min-height:36px }
.hero { position:relative; isolation:isolate; border-radius:26px; margin-top:24px; overflow:hidden;
  background:linear-gradient(110deg,#fbfaff 0%,#eef5ff 44%,#dfe4ff); box-shadow:var(--shadow);
  border:1px solid #fff; min-height:238px; display:flex; align-items:center; padding:32px 4.6% }
.hero::before { content:""; position:absolute; inset:0 0 0 27%; z-index:-1;
  background:linear-gradient(90deg,#f3f7ff,transparent 40%),var(--winter) 54% 57%/cover no-repeat;
  mask-image:linear-gradient(90deg,transparent,#000 31%) }
.hero::after { content:""; pointer-events:none; position:absolute; inset:8px; border:1px solid #fff9; border-radius:19px }
.eyebrow { color:#415e90; font-weight:650; font-size:.9rem; letter-spacing:.14em }
.eyebrow::before { content:"✦"; color:#aa712c; margin-right:9px }
h1 { color:#233f71; font-size:clamp(2.6rem,4.4vw,4rem); letter-spacing:.09em; margin:6px 0 12px;
  line-height:1.25; font-family:"STSong","Songti SC","Microsoft YaHei",serif; text-shadow:0 2px white }
.origin { color:#3c5375; font-weight:500; font-size:.94rem; text-shadow:0 1px 2px #fff }
.filters,.panel,.metric,.grade-link { background:var(--paperwhite); border:1px solid var(--line);
  border-radius:19px; box-shadow:var(--shadow) }
.filters { display:flex; align-items:center; flex-wrap:wrap; padding:17px 22px; gap:14px 20px }
form,form label,.segment { display:flex; align-items:center; flex-wrap:wrap; gap:10px }
form,button,.action,input,select,summary { font:inherit }
form label { color:var(--muted); font-weight:550; gap:8px }
form label,button,.action,.segment,select,input { font-size:.94rem }
button,.action,input,select { padding:8px 14px; min-height:42px; min-width:0; max-width:100%;
  border:1px solid #cbdcea; border-radius:10px; color:var(--ink); background:#fff; font-weight:550 }
button,.action,.pager a[aria-current],.period a[aria-current],.trait-tabs input:checked+label {
  background:var(--blue); color:#fff; border-color:transparent; border-radius:10px }
button,.action { display:inline-flex; align-items:center; justify-content:center; font-weight:650; padding-inline:20px }
button:hover,.action:hover { background:#164b8c; text-decoration:none; color:white }
.cal .text-link,.lookup .text-link { font-size:.9rem; padding:0 4px }
.segment { gap:4px; font-weight:600 }
.period { margin-left:auto; background:#f0f5fa; border-radius:13px; padding:4px }
.segment a,.segment summary,.pager a { padding:9px 17px; min-height:40px; line-height:1.5; border-radius:10px }
.segment a:hover,.pager a:hover,.match a:hover,.trait-tabs label:hover { background:#e4f0fc; color:#18538d; text-decoration:none }
.segment a[aria-current] { font-weight:700 }
.source { width:100%; border-top:1px solid #e2ebf2; padding-top:13px }
.source a[aria-current] { background:#ddecff; color:#184e92 }
.precise[open] { flex-basis:100%; display:flex; flex-wrap:wrap; align-items:center }
.precise[open] summary { background:#eef5fb; width:fit-content }
summary { min-height:40px; padding:8px 0 }
.scope { padding:0 5px; gap:6px 16px }
.scope h2 { font-size:1.46rem }
.range { margin-left:auto; font-weight:600; color:#364f6f }
.selected { display:inline-flex; align-items:center; gap:6px; padding:4px 12px; background:#fff; color:#154f87;
  border:1px solid #bdcfe2; border-radius:25px; font-size:.92rem }
.overview { display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); gap:14px }
.metric { --hue:#336698; --tint:#e3f2ff; position:relative; isolation:isolate; padding:20px 22px;
  background:linear-gradient(125deg,#fff 10%,var(--tint)) }
.metric.aqua { --hue:#236b71; --tint:#dff9f2 }
.metric.lilac { --hue:#6448a3; --tint:#efeaff }
.metric.amber { --hue:#8a5322; --tint:#fff2d7 }
.metric h3 { color:var(--hue); font-size:.99rem }
.metric p { font-weight:750; font-size:clamp(1.5rem,2.25vw,2.15rem); line-height:1.3; margin:8px 0 7px;
  letter-spacing:-.025em; text-shadow:0 0 8px #fff,0 1px white }
.metric span { color:#455c74; font-size:.86rem }
.metric :is(img,.guide-pet) { position:absolute; right:8px; top:4px; z-index:-1; width:24%; object-fit:contain }
.metric[aria-current] { border-color:#7caadb; box-shadow:inset 0 0 0 1px #86b8e7 }
a.metric:hover { border-color:var(--hue); text-decoration:none; color:inherit }
.context { padding:0 4px; line-height:1.55; color:#364f6c; gap:4px 22px }
.note { color:var(--muted); font-size:.91rem; line-height:1.65 }
main>.note { margin-top:-9px; padding:0 4px }
.panel { padding:24px 26px; min-width:0 }
.panel-title { justify-content:space-between; gap:6px 12px; margin-bottom:18px }
.panel h2::before,.about h2::before { content:""; display:inline-block; background:#5e94d0; width:5px;
  height:1.04em; vertical-align:-.14em; margin-right:10px; border-radius:4px }
.panel-title span { font-size:.88rem; color:var(--muted) }
.pair { display:grid; grid-template-columns:minmax(0,1.35fr) minmax(0,1fr); gap:18px }
.breakdown { display:grid; grid-template-columns:minmax(136px,31%) minmax(0,1fr); align-items:center; gap:22px }
.ring { width:100%; max-width:208px; aspect-ratio:1; margin:auto; border-radius:50%; display:grid; place-items:center }
.ring>div { display:flex; flex-direction:column; justify-content:center; align-items:center; width:74%; aspect-ratio:1;
  border-radius:50%; background:white; font-size:.86rem; text-align:center; color:var(--muted) }
.ring b { color:var(--ink); font-size:1.23rem; max-width:92% }
table { border-collapse:collapse; width:100%; font-size:.9rem }
td,th { text-align:right; border-bottom:1px solid #e3ecf4; padding:9px 4px; font-weight:500 }
th:first-child { text-align:left }
thead th { color:#4b637e; font-size:.82rem; font-weight:600 }
th a { color:var(--link); font-weight:600; display:inline-block }
.dot { display:inline-block; width:10px; height:10px; background:var(--color); border-radius:50%; margin-right:6px }
.pair .note { margin-top:14px }
.bars { display:grid; gap:13px; margin:24px 0 21px }
.bars>div { display:grid; grid-template-columns:4.5rem minmax(25px,1fr) minmax(3rem,auto) 4.1rem;
  align-items:center; gap:10px; font-size:.9rem }
.bars>div>*:nth-child(n+3) { text-align:right }
.track { background:#edf3f8; border-radius:8px; overflow:hidden; height:12px }
.track>* { display:block; height:100%; border-radius:inherit; background:linear-gradient(90deg,#5084c9,#7bc4d5) }
.bars>div:first-child .track>div { background:#a9bbce }
.empty { padding:25px 12px; text-align:center; border-radius:12px; background:#f5f9fc }
.empty p { color:var(--muted); margin-top:5px; font-size:.92rem }
)css"
R"css(
.prism { background:linear-gradient(#fff,#fff) padding-box,
  linear-gradient(105deg,#8fc7df,#a4dcd2,#e4cd9d,#e8a0be,#b1abe7) border-box; border:2px solid transparent }
.prism h2::before { background:linear-gradient(#3882dc,#51ae9d,#e7ad55,#e77bad,#9572ce) }
.pool { gap:7px; margin-bottom:16px }
.pool strong { margin-right:4px }
.pool span { padding:5px 10px; border-radius:9px; background:#f1edff; color:#5c4397; font-size:.92rem }
.pool small { margin-left:auto }
.unlock { background:linear-gradient(108deg,#eff8ff,#f3f2fe); padding:16px 24px; gap:24px; border-radius:15px }
.unlock h3 { font-size:1.08rem }
.unlock p { font-size:.91rem; color:var(--muted); margin:5px 0 12px }
.trait-scope { gap:7px 18px }
.trait-scope strong { font-size:1.04rem }
.trait-scope span { color:var(--muted); font-size:.9rem; margin-right:auto }
.trait-tabs { display:flex; position:relative; min-inline-size:0; border:0; padding:0; gap:7px; flex-wrap:wrap;
  margin-top:14px }
.trait-tabs label { background:#f2f5fa; line-height:1.6; padding:9px 18px; font-size:.94rem;
  font-weight:600; text-align:center; border-radius:10px }
.trait-content { display:none; flex-basis:100%; margin-top:9px; order:1; min-width:0 }
.trait-tabs input:checked+label+.trait-content { display:block }
.readings { background:#f5f8fc; padding:11px 16px; border-radius:10px; gap:7px 36px; font-size:.95rem }
.readings b { font-size:1.12rem; color:#38346f }
.traits { display:grid; margin:10px 0; font-size:.94rem }
.traits>div { display:grid; align-items:center; gap:6px 26px;
  grid-template-columns:minmax(110px,1.3fr) minmax(78px,.8fr) minmax(115px,2.8fr) minmax(78px,.75fr);
  padding:11px 15px; border-bottom:1px solid #e6edf3; text-align:right }
.trait-head { color:var(--muted); font-size:.88rem; font-weight:600 }
.traits>div>span:first-child { text-align:left }
.trait small { margin-left:12px }
.trait>span:nth-child(3) { display:grid; grid-template-columns:minmax(0,1fr) 4.6rem; align-items:center; gap:12px }
.trait .track>i { background:linear-gradient(100deg,#548bd5,#77bfba 38%,#e8b574 62%,#ca8cc6) }
.suppressed { grid-column:2/-1; font-size:.9rem; color:var(--muted) }
.grade-link { padding:10px 24px; gap:4px 14px }
.grade-link strong { color:var(--link); margin-left:auto }
.grades { display:grid; grid-template-columns:repeat(9,minmax(0,1fr)); margin-top:12px; gap:10px }
.grades>div { display:flex; flex-direction:column; align-items:center; gap:6px; font-size:.95rem;
  --badge:#5b7696; text-align:center }
.grades b { font-size:1.15rem; color:var(--badge) }
.grades span { font-size:.88rem; color:var(--muted) }
.grades>div:nth-child(n+4) { --badge:#147974 }
.grades>div:nth-child(n+6) { --badge:#6656ad }
.grades>div:nth-child(n+7) { --badge:#a45826 }
.grades>div:last-child { --badge:#b13b66 }
.grades .track { height:95px; width:30px; display:flex; align-items:end }
.grades .track>div { width:100%; height:var(--share); background:var(--badge); opacity:.78 }
.legend { color:var(--muted); font-size:.88rem; gap:6px 18px }
.legend span:first-child { margin-right:auto; color:var(--ink); font-weight:600 }
.legend i { width:10px; height:10px; margin-right:6px; border-radius:3px; display:inline-block }
.chart { display:grid; grid-template-columns:repeat(30,minmax(0,1fr)); align-items:stretch; gap:5px;
  height:175px; border-bottom:1px solid #afc4dc; margin:18px 16px 34px 2px;
  background:repeating-linear-gradient(0deg,#deebf6 0 1px,transparent 1px 25%) }
.chart>* { position:relative }
.chart a { display:flex; flex-direction:column-reverse }
.chart i:last-child { border-radius:6px 6px 0 0 }
.chart a:hover { background:#dbeeff }
.gap,.key-gap { background:repeating-linear-gradient(130deg,#edf2f7 0 2px,#f9fbfc 2px 7px) }
.axis { display:flex; justify-content:space-between; align-items:center; font-size:.8rem;
  color:var(--muted); margin:4px 8px 8px 0 }
.axis span { white-space:nowrap }
.chart { margin-bottom:0 }
.range,.trait-scope,.legend { font-variant-numeric:tabular-nums }
.panel .no-art { vertical-align:middle }
.daily { padding-top:5px }
.lookup,.tile-facts { display:flex; align-items:center; gap:10px 16px; flex-wrap:wrap }
.lookup input { width:min(22rem,100%) }
.atlas { background:linear-gradient(#fffffff0,#fffffff0),var(--paper) center/cover }
.atlas .note { margin:14px 0 }
.tiles { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:14px }
.tile { min-width:0; border:1px solid #d9e5ee; border-radius:16px; background:#ffffffde; padding:13px 17px 6px;
  box-shadow:0 2px 6px #345b8b06 }
.pet { display:flex; align-items:center; flex-wrap:wrap; gap:8px 14px; border-radius:10px }
.pet:hover strong { color:var(--link) }
.avatar { position:relative; display:grid; place-items:center; width:72px; height:72px;
  border-radius:50%; background:radial-gradient(#fff,#dcedff) }
.avatar :is(img,.guide-pet) { width:66px; height:66px }
.no-art { width:40px; color:var(--muted); font-size:1.6rem; display:inline-flex; justify-content:center }
.rank { position:absolute; top:-3px; left:-4px; min-width:23px; line-height:23px; padding-inline:4px;
  border-radius:9px; background:#d9e7f4; color:#304e72; font-size:.79rem; font-weight:750; text-align:center }
.tile:first-child .rank { background:#ffe6aa; color:#7e4a11 }
.pet-name { display:grid; gap:3px; min-width:0 }
.pet-name strong { font-size:1.06rem }
.pet-name>span { font-size:.8rem; color:var(--muted) }
.element { margin-right:2px }
.pet-n { margin-left:auto; font-size:1.17rem }
.tile-facts { padding:9px 0; gap:3px 13px; font-size:.88rem; color:#3d5977 }
.tile-actions { border-top:1px solid var(--line); font-size:.88rem; justify-content:space-between; gap:0 7px }
.pager { justify-content:center; gap:5px; margin-top:16px; font-size:.94rem }
.pager a { padding-inline:13px; min-width:40px; text-align:center }
.more { margin-top:14px }
.match { gap:10px }
.match a { display:flex; align-items:center; gap:6px; padding:7px; border-radius:10px; background:#eff5fb }
.about { background:linear-gradient(105deg,#fffffff7 25%,#ffffffcf),var(--sky) center/cover }
.about h3 { margin:17px 0 5px }
.about p { color:#3f5671; max-width:72em; font-size:.94rem; line-height:1.9 }
.about details { margin-top:8px }
footer>.wrap { padding:26px 6px 34px; color:var(--muted); font-size:.88rem; gap:0 18px }
footer span:nth-child(2) { margin-right:auto }
@media(min-width:1000px) {
  .trait-tabs label { min-width:130px }
}
@media(max-width:1160px) {
  .breakdown { gap:13px; grid-template-columns:minmax(120px,29%) minmax(0,1fr) }
  .pair { grid-template-columns:minmax(0,1.4fr) minmax(0,1fr); gap:14px }
  .metric { padding:18px }
  .panel { padding:20px }
  .tile { padding-inline:13px }
  .pet { gap:8px }
  .tiles { grid-template-columns:repeat(2,minmax(0,1fr)) }
  .hero::before { left:31% }
}
@media(max-width:1010px) {
  .period { margin-left:0 }
  .pair { grid-template-columns:minmax(0,1fr) }
  .breakdown { grid-template-columns:minmax(130px,35%) minmax(0,1fr); gap:22px }
  .overview { grid-template-columns:repeat(2,minmax(0,1fr)) }
  .metric { padding:19px 22px }
  .metric :is(img,.guide-pet) { right:16px; top:8px }
  .hero::before { left:37%; background-position:center,63% center }
  .hero { min-height:215px }
}
@media(max-width:760px) {
  main { gap:14px }
  .topbar { justify-content:center; gap:0; padding:6px 0; flex-direction:column }
  .brand { font-size:1rem }
  .brand :is(img,.guide-pet) { width:34px; height:34px }
  .topbar nav { font-size:.86rem; gap:0 18px; justify-content:center }
  .hero { margin-top:12px; padding:24px; border-radius:18px; min-height:190px }
  .hero::before { left:34%; background-position:center,62% center }
  .hero>div { max-width:48% }
  .origin,.eyebrow { font-size:.85rem; letter-spacing:0 }
  .segment a,.segment summary { padding:9px 12px }
  .filters { padding:14px }
  .filters form,.lookup { width:100%; gap:10px }
  form label { display:grid; gap:4px }
  form { align-items:end }
  .filters form label,.lookup label { flex:1 1 auto }
  .panel { padding:18px }
  .scope h2 { font-size:1.26rem }
  .range { font-size:.88rem }
  .metric { padding:16px }
  .overview { gap:10px }
  .trait small { display:block; margin-left:0 }
  .traits>div { gap:8px; padding:9px 3px }
  .chart { height:134px; gap:3px; margin-right:17px }
  .tiles { grid-template-columns:minmax(0,1fr) }
  .tile { padding:12px 16px 6px }
  .pet { gap:10px }
  .grades { grid-template-columns:1fr; gap:8px }
  .grades>div { flex-direction:row; display:grid; align-items:center; gap:10px;
    grid-template-columns:2.8rem minmax(30px,1fr) minmax(3.5rem,auto) 4.25rem; text-align:right }
  .grades b { text-align:left; font-size:1.02rem }
  .grades .track { height:12px; width:100% }
  .grades .track>div { width:var(--share); height:100% }
  .chart i:last-child { border-radius:3px 3px 0 0 }
  .grade-link { padding:12px }
  .unlock { padding:14px; gap:12px; flex-wrap:nowrap }
  .unlock :is(img,.guide-pet) { width:65px; height:65px }
}
)css"
R"css(
@media(max-width:595px) {
  .wrap { width:94% }
  .topbar nav { gap:0 14px; font-size:.82rem }
  .hero { min-height:164px; padding:18px 16px 18px 21px }
  .hero>div { max-width:61% }
  .hero::after { inset:5px; border-radius:13px }
  .hero::before { left:25%; mask-image:linear-gradient(90deg,transparent,#000 53%);
    background-position:center,69% 54% }
  .eyebrow { font-size:.77rem }
  .eyebrow::before { display:none }
  h1 { font-size:2.18rem; margin:4px 0 7px }
  .origin { max-width:11em; line-height:1.6; text-shadow:0 1px 2px white,0 0 5px white }
  .filters,.panel,.grade-link { border-radius:15px; padding:15px }
  .filters { gap:10px }
  .cal label:nth-of-type(2) { flex-basis:48% }
  .cal button,.lookup button { flex-grow:1 }
  .period { width:100%; justify-content:stretch; display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); text-align:center }
  .segment a,.segment summary { padding:10px 5px; font-size:.85rem }
  .source { gap:3px; justify-content:space-between }
  .source a { flex:1 0 auto; text-align:center }
  .precise { flex-basis:100% }
  .source summary { width:100%; text-align:center; min-height:36px; padding:6px 10px }
  .precise .segment { width:100%; gap:3px }
  .precise[open] summary { width:100% }
  .source .precise a { flex-basis:28% }
  .range { flex-basis:100%; font-size:.88rem; margin:0 }
  .scope { gap:4px 12px }
  .metric { padding:13px; border-radius:15px }
  .metric h3 { font-size:.88rem; max-width:80% }
  .metric p { font-size:1.34rem; margin:6px 0 }
  .metric :is(img,.guide-pet) { width:29px; height:29px; right:5px; top:7px }
  .metric span,.metric small { font-size:.79rem }
  .metric:nth-child(n+3) h3 { max-width:none }
  .context { font-size:.92rem; flex-direction:column; align-items:flex-start }
  main>.note { margin-top:-4px }
  .panel-title { margin-bottom:12px }
  .panel h2 { font-size:1.12rem }
  .breakdown { grid-template-columns:1fr; gap:10px }
  .ring { max-width:170px }
  td,th { font-size:.8rem; padding:8px 3px }
  thead th { font-size:.77rem }
  .dot { width:8px; height:8px; margin-right:4px }
  .bars>div { grid-template-columns:4rem minmax(22px,1fr) minmax(3rem,auto) 3.5rem; gap:6px; font-size:.82rem }
  .trait-tabs { gap:3px }
  .trait-tabs label { padding:10px 2px; font-size:.84rem; flex:1 0 auto }
  .trait-content { width:100% }
  .readings { padding:9px 12px; gap:6px 16px; font-size:.84rem }
  .readings b { font-size:.95rem }
  .traits>div { grid-template-columns:minmax(62px,1fr) minmax(48px,.8fr) minmax(60px,1fr) minmax(56px,1fr);
    font-size:.84rem; padding:8px 0; gap:3px }
  .trait small { font-size:.73rem }
  .trait>span:nth-child(3) { grid-template-columns:1fr; gap:3px }
  .trait>span:nth-child(3) .track { order:2; height:5px }
  .unlock { padding:12px; gap:6px; align-items:flex-start }
  .unlock :is(img,.guide-pet) { width:45px; height:45px }
  .unlock .action { padding-inline:10px; font-size:.85rem }
  .grade-link :is(img,.guide-pet) { width:36px; height:36px }
  .lookup label:first-child { flex-basis:100% }
  .lookup input { width:100% }
  .lookup select,.cal select,input[type=date] { width:100%; font-size:.94rem }
  input,select { font-size:1rem; padding-inline:9px }
  .pager { gap:4px }
  .pager a { min-width:35px; padding-inline:6px }
  .legend span:first-child { flex-basis:100% }
  .chart { margin:14px 16px 28px 10px; height:116px; gap:2px }
  .axis { font-size:.72rem; margin-right:4px }
  .chart { margin-bottom:0 }
  .daily table { table-layout:fixed }
  .daily th:first-child { width:20% }
  .daily td,.daily th { font-size:.76rem; padding:7px 2px }
  .pool small { width:100% }
  footer>.wrap { padding-block:18px }
}
@media(max-width:390px) {
  .topbar nav { gap:0 11px }
  .hero { min-height:151px }
  .origin,.eyebrow { font-size:.74rem }
  .hero>div { max-width:68% }
  h1 { font-size:2rem }
  .metric { padding:11px }
  .metric p { font-size:1.2rem }
  .metric :is(img,.guide-pet) { width:24px; height:24px; top:9px }
  .panel,.filters { padding:12px }
  .segment a { font-size:.81rem }
  .trait-tabs label { font-size:.79rem }
  .traits>div { font-size:.79rem }
  .unlock :is(img,.guide-pet) { display:none }
  .lookup label { min-width:0 }
  .legend { gap:4px 10px; font-size:.79rem }
  .bars>div { grid-template-columns:3.5rem minmax(14px,1fr) minmax(2rem,auto) 3.2rem; font-size:.78rem }
}
)css"
R"css(
.origin span::before { content:" · " }
.precise[open] .segment { padding-top:6px }
.legend b { color:#304d75; font-weight:600 }
.brief { display:flex; gap:10px 16px; flex-wrap:wrap }
.brief a { position:relative; padding:17px 20px; min-width:0; flex:1 1 245px; border-radius:16px;
  background:linear-gradient(105deg,#fffffffa,#f7fbfff0); color:#365476; border:1px solid #d5e4f0; font-size:.9rem }
.brief a:hover { border-color:#89b3dc }
.brief a:has(:is(img,.guide-pet)) { padding-right:82px }
.brief :is(img,.guide-pet) { position:absolute; right:15px; bottom:14px }
.brief small { display:block; margin-bottom:4px }
.brief b { margin-right:11px; color:#245c92; font-size:1.18rem }
.brief a:first-child b { color:#7043a3 }
.brief a:nth-child(2) b { color:#18756d }
.overview.big p { font-size:clamp(1.1rem,1.4vw,1.55rem); line-height:1.5 }
.overview.big .metric :is(img,.guide-pet) { height:36px; width:36px; top:10px }
.breakdown,.daily { container-type:inline-size }
.ring b { font-size:clamp(.95rem,1.4vw,1.26rem) }
.breakdown:has(td.large-n) { grid-template-columns:1fr }
.breakdown:has(td.large-n) .ring { max-width:204px }
.breakdown:has(td.large-n) .ring b { font-size:.94rem }
.lookup input { width:min(17rem,100%) }
@media(min-width:761px) {
  .lookup label { flex-wrap:nowrap; white-space:nowrap; min-width:0 }
  .lookup input { width:17rem; min-width:0; flex:1 1 auto }
  .cal,.lookup { row-gap:10px }
}
@media(max-width:1130px) {
  .overview.big { grid-template-columns:repeat(2,minmax(0,1fr)) }
  .overview.big p { font-size:1.4rem }
  .overview.big .metric :is(img,.guide-pet) { right:10px }
  .brief { gap:10px }
}
@media(max-width:850px) {
  .brief a { flex-basis:210px; padding:13px 16px }
  .brief a:has(:is(img,.guide-pet)) { padding-right:12px }
  .brief :is(img,.guide-pet) { width:36px; height:36px; top:4px; right:7px }
}
@media(max-width:595px) {
  .overview.big { grid-template-columns:1fr }
  .overview.big .metric { display:grid; grid-template-columns:1fr auto; align-items:baseline;
    column-gap:9px; padding:14px }
  .overview.big .metric h3 { max-width:none; grid-column:1/-1 }
  .overview.big .metric p { font-size:1.28rem; margin:3px 0 }
  .overview.big .metric :is(img,.guide-pet) { width:29px; height:29px; right:14px; top:6px }
  .overview.big .metric span { grid-column:1/-1 }
  .brief { gap:6px }
  .brief a { padding:10px 15px; font-size:.85rem }
  .brief small { margin-bottom:0 }
  .brief :is(img,.guide-pet) { top:10px; width:39px; height:39px }
  .origin span { display:block }
  .origin span::before { content:none }
  .hero::before { mask-image:linear-gradient(90deg,transparent,#000 57%) }
  .precise[open] summary { min-height:38px }
  .type-head { font-size:.8rem }
  .trait-head { line-height:1.3 }
}
@container(max-width:850px) {
  .daily table { display:block; table-layout:auto }
  .daily thead,.breakdown:has(td.large-n) thead { position:absolute; width:1px; overflow:hidden; clip-path:inset(50%); white-space:nowrap }
  .daily tbody,.breakdown:has(td.large-n) tbody { display:grid; gap:8px }
  .daily tr,.breakdown:has(td.large-n) tr { display:grid; grid-template-columns:1fr 1fr;
    border-bottom:1px solid var(--line); padding-bottom:6px; gap:2px 8px }
  .daily th:first-child,.breakdown:has(td.large-n) th:first-child { grid-column:1/-1; width:auto; font-size:.9rem }
  .daily td,.daily th,.breakdown:has(td.large-n) td,.breakdown:has(td.large-n) th {
    text-align:left; font-size:.84rem; padding:3px 0; border:none }
  .daily td::before,.breakdown:has(td.large-n) td::before { content:attr(data-head); display:block; color:var(--muted); font-size:.78rem }
  .daily a { min-height:30px }
}
@container(max-width:385px) {
  .breakdown thead { position:absolute; width:1px; overflow:hidden; clip-path:inset(50%); white-space:nowrap }
  .breakdown tbody { display:grid; gap:9px }
  .breakdown tr { display:grid; grid-template-columns:1fr .8fr 1fr; gap:3px 8px; border-bottom:1px solid var(--line) }
  .breakdown th { grid-column:1/-1 }
  .breakdown td,.breakdown th { padding:3px 0; text-align:left; border:none; font-size:.85rem }
  .breakdown td::before { content:attr(data-head); display:block; color:var(--muted); font-size:.76rem }
}


@media(max-width:1160px) {
  .grades.large-grades { grid-template-columns:1fr; gap:9px }
  .grades.large-grades>div { flex-direction:row; display:grid; align-items:center; gap:8px;
    grid-template-columns:2.6rem minmax(24px,1fr) minmax(6rem,auto) 4rem; text-align:right }
  .large-grades b { text-align:left; font-size:1rem }
  .large-grades .track { height:12px; width:100% }
  .large-grades .track>div { width:var(--share); height:100% }
}
@media(max-width:760px) {
  .large-traits>.trait-head { display:none }
  .large-traits>.trait { grid-template-columns:minmax(90px,1.15fr) 1fr 1fr; gap:6px; padding-block:11px;
    text-align:left; align-items:start; font-size:.83rem }
  .large-traits>.trait span:first-child { grid-column:1/-1 }
  .large-traits>.trait span small { display:inline; margin-left:9px }
  .large-traits>.trait>span:nth-child(3) { grid-template-columns:1fr; gap:0 }
  .large-traits>.trait>span:nth-child(3) .track { order:2; height:5px }
  .large-traits [data-head]::before { display:block; content:attr(data-head); font-size:.75rem; color:var(--muted) }
  .large-traits .suppressed { grid-column:1/-1 }
  .lookup { align-items:flex-end }
}
)css"
R"css(
.compare,.tiers>div,.level { display:flex; align-items:center; flex-wrap:wrap; gap:6px 12px }
.compare { justify-content:space-between; font-size:.96rem; color:#354f6d; padding:0 4px }
.tiers,.heat,.heat .row { display:grid; gap:8px; margin:16px 0 }
.tiers { grid-template-columns:repeat(5,minmax(0,1fr)); margin-bottom:0 }
.tiers>div { justify-content:space-between; background:#f3f8fd; border:1px solid #dceaf7; border-radius:14px; padding:15px; font-size:.94rem }
.tiers .track { width:100%; height:7px }
.tiers span:last-child { color:var(--muted); font-size:.9rem }
.heat .row { grid-template-columns:5.6rem repeat(9,minmax(0,1fr)); margin:0; align-items:stretch }
.heat .row>b { align-self:center }
.level { font-size:.9rem; flex-direction:column; padding:8px 0; border-radius:9px; gap:2px;
  background:rgb(55 134 186 / var(--strength)); color:#163c5c; font-variant-numeric:tabular-nums }
.level.peak { box-shadow:inset 0 0 0 2px #1c669f }
@media(max-width:1010px) {
  .heat .row { gap:5px; grid-template-columns:4.8rem repeat(9,minmax(0,1fr)) }
  .level { font-size:.78rem }
  .tiers { gap:6px }
  .tiers>div { padding:11px }
}
@media(max-width:850px) {
  .heat { grid-template-columns:repeat(2,minmax(0,1fr)); gap:16px }
  .heat .row { grid-template-columns:repeat(3,minmax(0,1fr)); gap:4px }
  .heat .row>b { grid-column:1/-1 }
  .level { font-size:.86rem; padding:5px 0 }
  .tiers { grid-template-columns:1fr }
  .tiers>div { display:grid; gap:8px; grid-template-columns:5rem minmax(45px,1fr) auto auto; padding:6px 12px }
  .tiers .track { grid-row:1; grid-column:2 }
  .tiers>div span:last-child { min-width:7rem; text-align:right }
}
@media(max-width:595px) {
  .tiers>div { gap:4px 8px; grid-template-columns:1fr auto; padding:8px 12px }
  .tiers>div span { text-align:right }
  .tiers .track { grid-row:2; grid-column:1 }
  .heat { gap:12px 8px }
  .level { font-size:.78rem }
}
@media(max-width:480px) {
  .heat { grid-template-columns:1fr }
  .level { font-size:.87rem; display:flex; flex-direction:row; justify-content:space-evenly; gap:0 3px }
}
.wide-bands { gap:7px; margin-block:12px }
.wide-bands>div { grid-template-columns:5.2rem minmax(10px,1fr) minmax(3rem,auto) 4rem }
@media(max-width:595px) {
  .wide-bands>div { grid-template-columns:4.45rem minmax(10px,1fr) minmax(2rem,auto) 3.7rem }
}
.variants { margin-bottom:12px }
.variants a { background:#f0f5fb; font-size:.94rem }
.variants a[aria-current] { background:var(--link); color:white }
@media(max-width:595px) {
  .variants { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); text-align:center }
  .variants a { font-size:.84rem }
}

)css"
R"css(
.modes { display:grid; grid-template-columns:1fr 1fr; gap:5px; width:100%; padding:5px;
  border-radius:17px; background:#edf4fe }
.modes a { display:grid; place-items:center; min-height:47px; font-size:1.06rem; font-weight:bold; color:#496888;
  border-radius:13px }
.modes a[aria-current] { background:linear-gradient(105deg,#155ca8,#2270b8); color:white;
  box-shadow:0 3px 7px #19518b21 }
.modes a:last-child[aria-current] { background:linear-gradient(105deg,#534892,#7654ab) }
.modes a:hover { text-decoration:none; box-shadow:inset 0 0 0 2px #92c2ef }
.breeder { border-left:4px solid #8972c5 }
.incubator { display:flex; gap:14px; flex-wrap:wrap; align-items:end }
.incubator label { display:grid; gap:6px; min-width:0; flex:1 1 255px; color:var(--muted); font-weight:600 }
.incubator select { width:100%; min-width:0; color:var(--ink); text-overflow:ellipsis }
.incubator button { background:#6852a2 }
.incubator .text-link { align-self:end; padding:10px 2px }
.brood { padding-top:14px }
.brood summary { padding-block:3px }
.match a[aria-current] { box-shadow:inset 0 0 0 2px #6d55a3 }
.egg-row,.egg-head { display:grid; grid-template-columns:minmax(9.2rem,2.3fr) repeat(4,minmax(0,1fr));
  align-items:center; gap:8px; border-bottom:1px solid var(--line); padding:12px;
  font-variant-numeric:tabular-nums; text-align:right }
.egg-head { font-size:.9rem; font-weight:600; color:#46617c; background:#f3f7fc; margin-top:10px }
.egg-row strong,.egg-head span:first-child { text-align:left }
.egg-row b { color:#674391 }
.egg-row:hover,.egg-row[aria-current] { background:#f4f1fc; color:#513983; text-decoration:none }
.egg-row[aria-current] { box-shadow:inset 4px 0 #7654ab }
.results summary { padding:14px 0 }
.eggbook .lookup label { min-width:0 }
.eggbook summary { margin-block:12px }
.egg-grid { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:12px; margin-block:12px 6px }
.egg-tile { border-radius:16px; border:1px solid var(--line); padding:15px; background:linear-gradient(150deg,#fbfdff 20%,#eff6ff);
  display:flex; flex-direction:column; gap:6px; line-height:1.5 }
.egg-tile strong { font-size:1.02rem }
.egg-tile small { font-size:.84rem }
.egg-tile>span { font-size:.92rem; color:var(--muted) }
.egg-tile .yield { color:#574187; margin-top:auto; padding-top:7px; font-weight:600 }
.egg-tile:hover,.egg-tile[aria-current] { background:#f4f0fd; border-color:#8c7ecf;
  box-shadow:0 3px 12px #6a549317; text-decoration:none; color:var(--ink) }
.fledglings { display:flex; flex-wrap:wrap; gap:6px; align-items:center }
.fledglings:empty { display:none }
.fledglings>span { border-radius:50%; height:36px; width:36px; background:#e6eff9; display:grid; place-items:center }
@media(max-width:980px) {
 .egg-grid { grid-template-columns:repeat(2,minmax(0,1fr)) }
 .incubator label { flex-basis:35% }
 .egg-row,.egg-head { padding-inline:8px; font-size:.91rem }
}
@media(max-width:760px) {
 .incubator label { flex-basis:100% }
 .incubator button { flex-grow:1 }
 .egg-row { grid-template-columns:repeat(4,minmax(0,1fr)); text-align:left; gap:5px 10px }
 .egg-row strong { grid-column:1/-1 }
 .egg-row [data-head]::before { display:block; content:attr(data-head); color:var(--muted); font-size:.82rem; font-weight:500 }
 .egg-head { display:none }
}
@media(max-width:595px) {
 .egg-grid { grid-template-columns:minmax(0,1fr) }
 .egg-row { grid-template-columns:repeat(2,minmax(0,1fr)) }
 .egg-tile { padding:12px }
 .incubator { gap:9px }
 .incubator label { font-size:.92rem }
 .incubator select { font-size:.93rem }
 .modes a { font-size:1rem; min-height:42px }
}

/* Only the respawn study uses the matched windows and time grid. */
.study,.study-numbers>div,.focus-breakdown>article { min-width:0; overflow-wrap:anywhere }
.wave-strip,.study-heading,.focus-title,.study-clock,.wave-strip>div {
  display:flex; align-items:center; flex-wrap:wrap; gap:12px 22px }
.wave-strip,.study-heading { justify-content:space-between }
.wave-strip { padding:15px 24px; border:1px solid #c9deea; background:linear-gradient(105deg,#f5fdff,#f6faff 57%,#fffffff0);
  border-radius:18px; font-size:.93rem }
.wave-strip>span { color:#395d83 }
.wave-strip>div a,.study-jump a,.study-clock span { background:white; padding:9px 14px; border-radius:12px; box-shadow:0 2px 7px #345b8b0d }
.study-heading>div:first-child { flex:1 1 360px }
.study .note { margin:12px 0 6px; color:#4b6582 }
.study-heading .note { max-width:47em }
.study-clock { text-align:center; font-size:.88rem; color:#476585; gap:8px }
.study-clock span { background:#eaf2fc }
.study-clock span:last-child { background:#e2f6f2; color:#13625f }
.study-clock i { font-style:normal }
.study-numbers,.focus-breakdown { display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); gap:13px; margin:18px 0 }
.study-numbers>div,.focus-breakdown article {
  border:1px solid #dce9f4; border-radius:17px; background:linear-gradient(140deg,#f5faff,#fff); padding:18px; color:#355675 }
.study-numbers strong,.pair-entry strong { display:block; font-size:clamp(1.3rem,2.2vw,1.88rem); color:#174b83; font-weight:700 }
.study small { display:block; overflow-wrap:anywhere; line-height:1.4; margin:3px 0 }
.study-more,.pair-entry { margin-top:14px; padding:13px 0 0; border-top:1px solid var(--line) }
.study-more summary { padding-block:6px }
.cohorts { width:100%; table-layout:fixed; margin-top:14px }
.cohorts td,.cohorts th { text-align:center; padding:12px 6px; font-size:.9rem; overflow-wrap:anywhere; white-space:normal }
.cohorts small { font-size:.8rem }
.cohorts tr:last-child,.cohorts td:last-child { background:#f1f6fb }
.pair-entry { display:grid; grid-template-columns:minmax(125px,1fr) minmax(140px,3fr) minmax(136px,1fr); gap:20px; align-items:center }
.pair-entry>div:last-child { text-align:right }
.pair-entry .track { height:13px }
.pair-entry small { margin:5px 0 }
.pair-entry .track>* { background:linear-gradient(94deg,#2679bb,#3aab9c) }
.focus-title { gap:15px; flex-wrap:nowrap; margin-top:14px }
.focus-title .note { margin-top:3px }
.focus-title :is(img,.guide-pet) { border-radius:16px; background-color:#edf6ff }
.focus-breakdown article>div { margin-top:12px; padding-top:6px; display:grid;
  grid-template-columns:minmax(0,1fr) auto; gap:2px 6px; align-items:center }
.focus-breakdown article>div>span:first-child { font-size:.94rem }
.focus-breakdown article strong { font-size:1.13rem; color:#185492 }
.focus-breakdown article>div:nth-of-type(2) strong { color:#725581 }
.focus-breakdown .track { display:block; height:9px; margin:5px 0 }
.focus-breakdown small,.focus-breakdown .track { grid-column:1/-1 }
.focus-breakdown article>div:nth-of-type(2) .track span { background:linear-gradient(90deg,#9678ba,#c791b8) }
.focus-breakdown article>p { border-top:1px solid var(--line); margin-top:12px; padding-top:12px; font-size:.88rem }
.study .lookup { margin:15px 0; align-items:flex-end; display:flex; flex-wrap:wrap }
.study .lookup label { min-width:0; flex:0 1 320px }
.study .lookup select { width:100%; text-overflow:ellipsis; min-width:0 }
@media(max-width:1090px) {
  .study-numbers,.focus-breakdown { grid-template-columns:repeat(2,minmax(0,1fr)) }
}
@media(max-width:1010px) {
  .cohorts,.cohorts tbody,.cohorts td,.cohorts th { display:block; width:100% }
  .cohorts thead { display:none }
  .cohorts tr { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:5px; margin-top:12px }
  .cohorts tr th,.cohorts tr td:last-child { grid-column:1/-1 }
  .cohorts td::before { content:attr(data-head); display:block; color:#4b6582; font-size:.86rem; text-align:center }
  .cohorts th,.cohorts td { padding:7px; text-align:center }
  .cohorts tr th { color:#224f80; background:#e5f1fb; border-radius:10px }
  .wave-strip { gap:12px }
  .wave-strip>div { order:3; flex-basis:100%; gap:5px 15px }
}
@media(max-width:650px) {
  .pair-entry { grid-template-columns:minmax(0,1fr) minmax(0,1fr); gap:9px }
  .pair-entry>div:nth-child(2) { order:3; grid-column:1/-1 }
  .wave-strip { padding:15px 12px }
  .wave-strip a { font-size:.86rem; padding:8px 5px }
  .study-numbers { gap:8px }
  .study-numbers>div { font-size:.88rem; padding:12px }
  .focus-breakdown { grid-template-columns:minmax(0,1fr) }
}
@media(max-width:465px) {
  .study-numbers { grid-template-columns:1fr }
  .study-numbers>div { display:flex; align-items:baseline; justify-content:space-between; gap:2px 8px; flex-wrap:wrap }
  .study-numbers small { flex-basis:100% }
}
/* Same-origin page swaps, tactile filters and charts. No client runtime,
   background polling or moving elements when reduced motion is requested. */
@view-transition { navigation:auto; }
@keyframes appear { from { opacity:.3; transform:translateY(7px) } }
@keyframes fill-line { from { transform:scaleX(0) } }
@keyframes fill-bar { from { transform:scaleY(0) } }
@keyframes reading { from { transform:translateX(-105%) } to { transform:translateX(250%) } }
@media (prefers-reduced-motion:no-preference) {
  ::view-transition-new(root) { animation:appear .24s both }
  ::view-transition-old(root) { animation:fade .16s reverse both }
  @keyframes fade { from { opacity:0 } }
  .metric,.tile,.brief a,.filters a,button,.action,.wave-strip a { transition:transform .18s,background-color .2s,box-shadow .2s }
  .metric :is(img,.guide-pet),.avatar :is(img,.guide-pet),.focus-title :is(img,.guide-pet) { transition:transform .24s }
  .metric:active,a.action:active,.filters a:active,button:active { transform:scale(.975) }
  .track>* { transform-origin:left; animation:fill-line .4s cubic-bezier(.22,.8,.35,1) }
  .grades .track>div,.chart i { transform-origin:bottom; animation:fill-bar .4s cubic-bezier(.22,.8,.35,1) }
  details[open]>:not(summary) { animation:appear .2s }
  body:has(a[href^="/?"]:active,button:active)::before {
    content:""; position:fixed; top:0; left:0; z-index:100; width:40%; height:3px;
    background:linear-gradient(to right,transparent,#1886cf,#6cd7db,transparent);
    animation:reading 1.1s infinite linear; pointer-events:none }
  @media(hover:hover) {
    .metric:hover,.tile:hover,.brief a:hover { transform:translateY(-2px); box-shadow:0 9px 24px #25538016 }
    .metric:hover :is(img,.guide-pet),.tile:hover .avatar :is(img,.guide-pet) { transform:translateY(-2px) rotate(-3deg) }
  }
}
@media(prefers-reduced-motion:reduce) {
  ::view-transition-old(root),::view-transition-new(root),::view-transition-group(root) { animation:none }
}

@media print {
  body { background:white }
  .filters,.topbar nav,.lookup,.tile-actions,.pager,footer a,.grade-link { display:none }
  .panel,.metric,.tile { box-shadow:none; break-inside:avoid }
  .trait-content { display:block; break-inside:avoid }
  .hero { min-height:0; margin-top:5px; padding:12px 0 }
  .hero::before { display:none }
}
)css";

// Public cache revision only. URLs remain local when illustration hosting changes.
inline std::string Revision(std::string_view data) {
    return std::to_string(data.size()) + "-" + std::to_string(std::hash<std::string_view>{}(data));
}

inline const std::string& StyleRevision() {
    static const auto revision = Revision(styles);
    return revision;
}

} // namespace kibo::web
