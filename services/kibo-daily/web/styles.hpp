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

)css"
R"css(
/* Observatory. The sky, orbit and local transitions don't fetch any frames. */
:root { --ink:#1b3053; --muted:#50688b; --line:#d6e4f4; --blue:#245fc5; --link:#1658af;
  --shadow:0 12px 34px #2648840a,0 3px 10px #26488406; --ease:cubic-bezier(.2,.82,.25,1) }
html { scroll-padding-top:10px }
body { background:radial-gradient(ellipse at 0 230px,#dadeff91,transparent 850px),
  radial-gradient(ellipse at 95% 370px,#cef0ff,transparent 980px),#f0f6fe }
header { border:0; position:relative; z-index:3; background:#ffffffed; box-shadow:0 2px 20px #1c2f600f }
.topbar { min-height:67px; gap:8px 17px; justify-content:space-between }
.brand { color:#1a366d; letter-spacing:.09em; font-size:1.21rem }
.brand img { border-radius:14px; background:linear-gradient(145deg,#eaf8ff,#d8e3ff); box-shadow:inset 0 0 0 1px #c6d9f9 }
.topbar nav { justify-content:center; gap:0 clamp(10px,1.85vw,34px) }
.topbar nav a { color:#425679; position:relative; min-height:44px }
.topbar nav a::after { content:""; position:absolute; bottom:3px; height:3px; border-radius:5px;
  background:linear-gradient(90deg,#4963eb,#54cced); left:0; width:100%; transform:scaleX(0) }
.topbar nav a:hover,.topbar .brand:hover { color:#175cbd; text-decoration:none }
.topbar nav a:hover::after,.topbar nav a:focus-visible::after { transform:scaleX(1) }
main { gap:20px }
.hero { position:relative; border:0; margin:0 calc((100% - 100vw)/2); padding:28px max(4.3vw,calc((100vw - 1160px)/2)) 76px;
  min-height:clamp(342px,30vw,472px); border-radius:0; box-shadow:none; color:white;
  background:linear-gradient(115deg,#14295c,#465e9d 37%,#819acf 60%,#9db8ed) }
body { overflow-x:clip }
.hero::before { inset:-1px 0; mask-image:none; z-index:-3;
  background:linear-gradient(90deg,#142a60fa,#203b78f0 17%,#354d8aaf 32%,#4667b730 49%,transparent 68%),
   linear-gradient(0deg,#58679950,transparent 40%),var(--winter) 75% 51%/cover no-repeat }
.hero::after { inset:0; background:linear-gradient(0deg,#e9f3ff6b,transparent 22%); border:none; border-radius:0; z-index:-2 }
.hero-copy { position:relative; max-width:55%; z-index:1; padding-left:6px }
.eyebrow { color:#d4e7ff; font-weight:600; letter-spacing:.18em; font-size:.86rem }
.eyebrow::before { display:inline-block; color:#ffdf98; font-size:1.2em; text-shadow:0 0 13px #ffc25d }
h1 { color:#fff; font-size:clamp(3.3rem,5.2vw,5rem); font-weight:850; line-height:1.2; letter-spacing:.14em;
  text-shadow:0 3px 18px #1a347076; margin:12px 0 14px; font-family:"STSong","Songti SC","Yu Mincho","SimSun",serif }
.origin { color:#f5faff; font-size:.97rem; text-shadow:0 1px 5px #122c6f }
.jump { display:inline-flex; flex-wrap:wrap; align-items:center; gap:12px; margin-top:19px; border-radius:26px;
  padding:8px 16px; min-height:42px; border:1px solid #ffffff70; color:#fff; font-weight:600;
  background:#10336862; font-size:.91rem; backdrop-filter:blur(9px) }
.jump:hover { color:#163969; background:white; text-decoration:none }
.orbit { pointer-events:none; position:absolute; width:clamp(460px,45vw,810px); aspect-ratio:1;
  border:1px solid #c7dfff38; border-radius:50%; left:calc(max(4.3vw, (100vw - 1160px)/2) - 10vw); top:-24%; z-index:-1 }
.hero>.orbit,.hero>.night { max-width:none }
.orbit i { position:absolute; border:1px dashed #c4eaff45; border-radius:50%; inset:6%; transform:rotate(24deg) }
.orbit i+i { inset:12%; border:1px solid #fff2 }
.orbit i::before,.orbit i::after { position:absolute; content:"✦"; left:50%; top:0; line-height:1;
  transform:translate(-50%,-50%); text-shadow:0 0 9px #c9fffc; font-size:24px; color:#ffe4a1 }
.orbit i::after { top:100%; font-size:14px; color:#c9fffc }
.night { position:absolute; inset:0; pointer-events:none; z-index:0 }
.night i { --d:0s; position:absolute; top:-12%; left:8%; width:6px; height:6px; border-radius:50%; opacity:0;
  background:#fff; box-shadow:0 0 10px 2px #e5f5ff,130px 55px 1px #ffffff9c,-45px 182px 2px #fff8 }
.night i:nth-child(2) { left:19%; --d:-5s }
.night i:nth-child(3) { left:32%; --d:-2s }
.night i:nth-child(4) { left:46%; --d:-6s }
.night i:nth-child(5) { left:52%; --d:-4s }
.night i:nth-child(6) { left:66%; --d:-8s }
.night i:nth-child(7) { left:74%; --d:-1s }
.night i:nth-child(8) { left:81%; --d:-3s }
.night i:nth-child(9) { left:97%; --d:-7s }
.night i:nth-child(10) { left:28%; --d:-1s }
.night i:nth-child(11) { left:62%; --d:-4s }
.night i:nth-child(12) { left:91%; --d:-6s }
.night i:nth-child(n+10) { width:130px; height:2px; border-radius:100%; box-shadow:0 0 5px #e9f9ff;
  background:linear-gradient(90deg,white,transparent) }
.filters { position:relative; z-index:1; margin-top:-65px; padding:18px 22px; gap:14px 18px;
  border-color:white; border-radius:23px; background:linear-gradient(125deg,#fffffff5,#f9fcffeF);
  backdrop-filter:blur(20px); box-shadow:0 13px 38px #1a448219,0 2px 6px #23447607 }
.modes { background:#edf3fc; padding:4px; border-radius:15px }
.modes a { display:flex; justify-content:center; align-items:center; gap:.55em; border-radius:12px; min-height:45px }
.modes a:before { content:"✧"; font-size:1.22em }
.modes a:last-child:before { content:""; width:.73em; height:.93em; border:2px solid currentColor; border-radius:50% 50% 52% 52% / 62% 62% 42% 42%; transform:rotate(20deg) }
.modes a[aria-current] { box-shadow:0 4px 14px #1664cb38; background:linear-gradient(116deg,#234fae,#267be4,#2d9bd9) }
.modes a:last-child[aria-current] { background:linear-gradient(116deg,#5243aa,#7f57c6,#ad6ec6) }
.realms,.period { background:#eaf1fb; padding:4px; border-radius:14px }
.realms a,.period a { display:flex; align-items:center; justify-content:center; padding:8px 14px; min-height:39px }
.realms a[aria-current] { background:#fff; color:#154da0; box-shadow:0 2px 7px #1b519c21 }
.realms a[aria-current]::before,.region::before { content:""; width:7px; height:7px; background:currentColor; border-radius:50%; margin-right:8px }
.region { min-height:32px; display:inline-flex; align-items:center; padding:5px 14px; border-radius:20px;
  font-size:.9rem; background:#d8e9ff; color:#174da1 }
.region.cn { background:#ffdfdf; color:#96344c }
.region.global { background:#cbf4ec; color:#095f56 }
.scope { margin-top:9px; gap:8px 14px }
.metric,.panel,.tile { border-radius:21px }
.metric { overflow:hidden; padding:21px 20px; box-shadow:0 6px 20px #28578f0a;
  background:radial-gradient(circle at 92% 7%,var(--tint) 0 28%,transparent 65%),#fffffff7 }
.metric h3 { max-width:76%; line-height:1.5 }
.metric img { width:27%; height:auto; right:3%; top:6%; filter:drop-shadow(0 7px 6px #1c375522) }
.metric p { letter-spacing:-.025em; font-size:clamp(1.5rem,2.43vw,2.5rem); margin-top:10px }
.metric::after { content:""; position:absolute; width:44px; height:4px; background:var(--hue);
  opacity:.6; bottom:0; left:21px; border-radius:6px 6px 0 0 }
.metric[aria-current] { box-shadow:0 6px 22px #4877dd17,inset 0 0 0 1px #8cb9fb }
.track { background:#eaf0f9 }
.panel-title h2 { letter-spacing:.015em }
@media(max-width:1140px) {
  .cal { order:2; width:100% }
  .source { order:3 }
  .period { margin-left:auto }
  .hero-copy { max-width:56% }
  .origin span { display:block }
  .origin span::before { content:none }
}
@media(max-width:800px) {
  .hero { min-height:320px }
  .topbar { flex-direction:row; justify-content:space-between; padding:9px 0 7px; gap:2px 10px }
  .topbar nav { order:3; flex-basis:100%; gap:0 16px; justify-content:flex-start }
  .topbar nav a { min-height:35px }
  .hero-copy { padding-left:0 }
  .origin,.eyebrow { font-size:.8rem; letter-spacing:0 }
  .hero::before { background-position:0 0,0 0,63% center }
  .filters { padding:14px }
  .metric { padding:16px }
  .jump { font-size:.81rem; margin-top:12px }
}
@media(max-width:660px) {
  .hero { min-height:312px; padding:26px 5vw 61px; align-items:flex-end }
  .hero::before { background:linear-gradient(0deg,#193670 3%,#243d71d9 27%,transparent 72%),
    linear-gradient(90deg,#233c737d,transparent 81%),var(--winter) 68% 40%/cover no-repeat }
  .hero>.hero-copy { max-width:100% }
  .hero h1 { font-size:clamp(2.3rem,10vw,3rem); margin:6px 0; text-shadow:0 2px 14px #101d4b }
  .hero .origin { font-size:.78rem; max-width:none }
  .hero .origin span { display:inline }
  .hero .origin span::before { content:" · " }
  .eyebrow { font-size:.77rem; color:white; text-shadow:0 2px 8px #22305f }
  .orbit { left:-180px; top:7% }
  .jump { padding:6px 13px; min-height:37px }
  .filters { padding:12px; margin-top:-51px; gap:10px; border-radius:20px }
  .realms,.period { width:100%; display:grid; grid-template-columns:repeat(3,minmax(0,1fr)) }
  .period { grid-template-columns:repeat(4,minmax(0,1fr)); order:2 }
  .period a,.realms a { padding:8px 2px; font-size:.86rem }
  .cal { gap:8px; order:1 }
  .cal label { flex-flow:row nowrap; min-width:0; max-width:100% }
  .cal input[type=date] { width:auto; flex-grow:1 }
  .cal button { padding:8px 14px }
  .cal .text-link { padding-inline:0 }
  .scope { margin-top:4px; gap:8px }
  .metric { padding:13px }
  .metric:nth-child(n) h3 { max-width:76% }
  .metric img { width:26%; top:8px }
  .metric p { font-size:1.37rem }
  main { gap:13px }
}
@media(max-width:370px) {
  .hero h1 { font-size:2.35rem }
  .cal label { flex-basis:100% }
  .metric h3 { font-size:.81rem }
  .metric { padding:10px }
  .metric p { font-size:1.23rem }
  .realms a,.period a { font-size:.8rem }
  .topbar nav { gap:0 12px }
}
)css"
R"css(
@property --arc { syntax:"<angle>"; inherits:false; initial-value:360deg }
@keyframes orbit { from { transform:rotate(10deg) } to { transform:rotate(370deg) } }
@keyframes drift {
  0% { opacity:0; transform:translate3d(4vw,0,0) }
  14% { opacity:.94 }
  55% { opacity:.74; transform:translate3d(-3vw,225px,0) }
  100% { opacity:.08; transform:translate3d(1vw,540px,0) }
}
@keyframes meteor {
  0%,65% { opacity:0; transform:translate3d(60px,-40px,0) rotate(-36deg) }
  70% { opacity:1 }
  85%,100% { opacity:0; transform:translate3d(-395px,291px,0) rotate(-36deg) }
}
@keyframes arrival { from { opacity:0; transform:translate3d(0,23px,0) scale(.975) } }
@keyframes art-in { from { transform:scale(1.12); filter:saturate(.5) } }
@keyframes wander { 0%,100% { transform:translateY(1px) rotate(0) } 48% { transform:translateY(-7px) rotate(-4deg) } }
@keyframes reveal { from { clip-path:inset(-30% 100% -30% -12%); letter-spacing:.3em }
  to { clip-path:inset(-30% -12%) } }
@keyframes pop { 0% { transform:scale(.7); opacity:.1 } 68% { transform:scale(1.055) } }
@keyframes ring-in { from { --arc:0deg } to { --arc:360deg } }
@keyframes expand { from { transform:scaleX(0) } }
@keyframes shine { 0%,42% { background-position:115% center } 70%,100% { background-position:-75% center } }
@keyframes fade-up { from { opacity:.38; transform:translateY(19px) } }
@keyframes page-out { to { opacity:0; transform:translateY(-12px) scale(.992) } }
@media(prefers-reduced-motion:no-preference) {
  html { scroll-behavior:smooth }
  ::view-transition-old(root) { animation:page-out .25s ease-in both }
  ::view-transition-new(root) { animation:arrival .48s var(--ease) .07s both }
  .hero::before { animation:art-in 1.8s var(--ease) both }
  .orbit i { animation:orbit 39s linear infinite }
  .orbit i+i { animation-direction:reverse; animation-duration:24s }
  .night i { animation:drift 8.5s linear var(--d) infinite }
  .night i:nth-child(even) { animation-duration:6.2s; width:4px; height:4px }
  .night i:nth-child(n+10) { animation:meteor 7s linear var(--d) infinite; width:140px; height:2px }
  .hero h1 { animation:reveal .94s var(--ease) both }
  .eyebrow,.origin,.jump,.filters,.scope,.metric,.brief { animation:arrival .71s var(--ease) backwards }
  .origin { animation-delay:.12s }
  .jump { animation-delay:.23s; transition:background .3s,color .3s }
  .jump b { animation:wander 1.65s ease-in-out infinite }
  .eyebrow::before { animation:orbit 8s linear infinite }
  .region,.realms a[aria-current],.period a[aria-current] { animation:pop .52s var(--ease) both }
  .realms a[aria-current]::before,.region::before { animation:pop 1.9s ease-out infinite }
  .metric:nth-child(2) { animation-delay:.1s }
  .metric:nth-child(3) { animation-delay:.18s }
  .metric:nth-child(4) { animation-delay:.26s }
  .metric img,.brand img { animation:wander 3.35s ease-in-out infinite }
  .metric:nth-child(2) img { animation-delay:-1.2s }
  .metric:nth-child(3) img { animation-delay:-2.1s }
  .metric:nth-child(4) img { animation-delay:-.65s }
  .metric:hover img,.tile:hover img { scale:1.13 }
  .brand img,.metric img,.tile img { transition:scale .32s var(--ease) }
  .brand:hover img { scale:1.15 }
  .metric::after { animation:expand .78s var(--ease) .15s backwards; transform-origin:left }
  .metric:hover,.tile:hover { transform:translateY(-5px); box-shadow:0 16px 32px #2949991a }
  .modes a[aria-current] { position:relative; overflow:hidden }
  .modes a[aria-current]::after { content:""; position:absolute; inset:0; pointer-events:none;
    background:linear-gradient(110deg,transparent 44%,#fff3 50%,transparent 56%) 115% center/250% 100%;
    animation:shine 5s ease-in-out infinite }
  .topbar nav a::after,.modes a,.jump,.segment a,.filters button { transition:all .28s var(--ease) }
  .ring { animation:ring-in 1.2s var(--ease) backwards; mask-image:conic-gradient(black var(--arc),transparent 0) }
  .track>*,.grades .track>div,.chart i { animation-duration:.95s }
  .chart a:hover i { filter:saturate(1.4); translate:0 -3px }
  .chart i { transition:translate .2s,filter .2s }
  details[open]>:not(summary) { animation:arrival .42s var(--ease) }
  @supports (animation-timeline:view()) {
    header::after { content:""; height:3px; pointer-events:none; z-index:9; top:0; position:fixed;
      left:0; width:100%; background:linear-gradient(90deg,#2874e8,#49d8e4,#b78dfe);
      transform-origin:left; animation:expand linear both; animation-timeline:scroll(root block) }
    .panel,.brief,.tile,.wave-strip { animation:fade-up linear backwards; animation-timeline:view(block);
      animation-range:entry 0% entry 16% }
    .track>*,.grades .track>div,.chart i,.ring { animation-timeline:view(block); animation-range:entry 0% cover 27%;
      animation-fill-mode:backwards }
  }
}

.clock-study .note { margin-top:12px }
.hour-picks,.hour-key,.hour-mix,.language { display:flex; flex-wrap:wrap; align-items:center; gap:4px 14px }
.hour-picks { margin-top:12px }
.hour-key { justify-content:space-between; padding:0 2px 14px }
.hour-key span { color:var(--muted); margin-right:auto; font-size:.91em }
.hour-key b { font-size:.92em; color:#155da2 }
.hour-plot { margin:16px 0; padding:16px; border-radius:19px; background:linear-gradient(125deg,#f5faff,#eef6ff 65%,#f8f3ff); border:1px solid #d3e5f9 }
.hour-chart { display:grid; grid-template-columns:repeat(24,minmax(0,1fr)); gap:10px clamp(3px,.6vw,10px); text-align:center }
.hour-chart i { display:flex; align-items:end; width:100%; height:clamp(72px,9vw,136px); overflow:hidden; border-radius:9px 9px 4px 4px; background:#dce8f570 }
.hour-chart b { width:100%; min-height:3px; background:linear-gradient(#42c7c5,#387ad4); border-radius:9px 9px 4px 4px; transform-origin:bottom }
.hour-chart .top-hour { background:linear-gradient(#ffce6c,#fa8562) }
.hour-chart span:hover b { filter:saturate(1.6) }
.hour-chart small { display:block; color:var(--muted); margin:5px 0; font-size:.84rem }
.hour-table { padding:0; margin:10px 0; list-style:none }
.hour-table li { display:grid; grid-template-columns:4em minmax(120px,.55fr) minmax(0,1fr); gap:4px 16px; align-items:baseline; border-top:1px solid var(--line); padding:9px 0; overflow-wrap:anywhere }
.hour-mix span::before { content:""; display:inline-block; margin-right:6px; width:.6em; height:.6em; border-radius:50%; background:var(--dot) }
.hour-rates li b,.hour-plot summary,.world-time>summary,.hour-rates summary { color:var(--link) }
.world-time,.hour-rates { margin-top:8px; padding:0 12px; border:1px solid var(--line); border-radius:16px }
.world-time>summary,.hour-rates summary,.hour-plot summary { padding:10px 0; cursor:pointer; font-weight:600 }
.world-time>summary span { float:right; color:var(--muted); font-size:.95rem }
.world-time .hour-rates { margin-bottom:12px }
@keyframes hour-rise { from { transform:scaleY(.04); opacity:.2 } }
@media (prefers-reduced-motion:no-preference) {
  .hour-chart b { animation:hour-rise .8s cubic-bezier(.17,.67,.19,1) backwards }
  @supports (animation-timeline:view()) {
    .hour-chart b { animation-timeline:view(block); animation-range:entry 0% cover 27% }
  }
}
@media(max-width:750px) {
  .hour-plot { padding:12px 9px }
  .hour-chart { grid-template-columns:repeat(12,minmax(0,1fr)) }
  .hour-chart small { font-size:.77rem }
  .hour-table li { grid-template-columns:minmax(0,auto) minmax(0,1fr); gap:4px 10px }
  .hour-mix,.hour-table li b { grid-column:1/-1 }
  .hour-rates li b::after { content:" / 100 h" }
}

.hour-picks a[aria-current],.language a[aria-current] { background:#1d61bd; color:white }
.language { gap:2px; margin-left:auto }
.language a { padding:8px 10px; font-size:.88rem }
.outcome-study h3 { display:flex; gap:6px 18px; flex-wrap:wrap; align-items:baseline; margin:22px 0 10px; font-size:1.03rem }
.outcome-study small { color:var(--muted); font-weight:500 }
.outcome-row { display:grid; grid-template-columns:minmax(0,1.6fr) minmax(0,1.1fr) minmax(0,1fr) minmax(0,1fr) minmax(0,1.45fr); align-items:center; gap:5px 12px; padding:8px 12px; border-top:1px solid var(--line); overflow-wrap:anywhere }
.outcome-row:nth-of-type(even) { background:#f4f9ff }
.outcome-row>a { font-weight:650 }
.outcome-row a[aria-current] { text-decoration:underline; text-underline-offset:5px }
.outcome-row>div { display:flex; flex-wrap:wrap; gap:0 12px; justify-content:flex-end }
.outcome-row a { display:inline-flex; align-items:center; min-height:36px }
.outcome-row b { color:#136b76 }
@media(max-width:980px) {
  .outcome-row { grid-template-columns:repeat(2,minmax(0,1fr)); font-size:.92rem; padding:10px 5px }
  .outcome-row>div { grid-column:1/-1; justify-content:flex-start; gap:0 24px }
  .outcome-row a { min-height:40px }
}
@media(max-width:550px) { .language { margin:0 auto } }

.modes { grid-template-columns:repeat(3,minmax(0,1fr)) }
.modes a span { text-align:center; line-height:1.25 }
.modes a small { display:block; color:inherit; font-size:.72rem; font-weight:600; margin-top:2px }
.kibo-modes { padding:3px; background:#edf3fc; border-radius:12px }
.kibo-modes a { color:#38577b; text-align:center }
.kibo-modes a[aria-current] { background:#fff; color:#17489b; box-shadow:0 1px 5px #36558229 }
.frequency-guide { margin:12px 0 22px; color:#355577; font-variant-numeric:tabular-nums }
.frequency-guide>div { display:grid; grid-template-columns:repeat(auto-fit,minmax(min(100%,300px),1fr)); gap:10px }
.frequency-guide>div>div { display:flex; flex-wrap:wrap; align-items:baseline; gap:5px 12px; padding:12px 15px;
  border-radius:16px; background:linear-gradient(120deg,#edf6ff,#f1f1fc); border:1px solid #d6e5f7 }
.frequency-guide strong { color:#1c4067; flex:auto }
.frequency-guide b { color:#1456a7 }
.frequency-guide small { width:100%; font-size:.86rem }
.frequency-guide details { margin-top:8px; font-size:.88rem }
.frequency-guide summary { cursor:pointer; color:#275d92; padding:4px 0 }
.frequency-guide p { margin-top:5px }
.memory-study .banner-grid { grid-template-columns:repeat(auto-fit,minmax(min(100%,268px),1fr)) }
.memory-study ul { padding:0; margin:8px 0; list-style:none }
.memory-study li { display:grid; grid-template-columns:2em minmax(0,1fr) minmax(3em,auto) 4.3em; gap:6px; align-items:center; padding:4px 0 }
.memory-study li b,.memory-study li small { text-align:right }
.memory-study .track { margin:0 }
@media(max-width:780px) { .modes { grid-template-columns:1fr 1fr 1.4fr } }
.modes a:last-child:before { content:"◇"; width:auto; height:auto; border:0; transform:none }
.modes a:nth-child(2):before { content:"☆" }
.modes a:nth-child(2)[aria-current] { background:linear-gradient(115deg,#954987,#b45c67,#be6b37) }
.modes a:last-child[aria-current] { background:linear-gradient(115deg,#135a86,#1c7779,#268a76) }
.banners .hour-picks { gap:4px }
.draw-dates { margin:16px 0; border-block:1px solid var(--line); padding:14px 0 }
.banner-grid,.draw-atlas { display:grid; grid-template-columns:repeat(auto-fit,minmax(min(100%,234px),1fr)); gap:12px; margin:14px 0 }
.banner-grid article,.draw-metrics>div { padding:16px; background:linear-gradient(132deg,#f3f8ff,#f8f6ff);
    display:flex; flex-direction:column; border:1px solid #d9e6f5; gap:4px; border-radius:17px }
.banner-grid article.chosen,.draw-atlas a[aria-current] { border-color:#336fc0; background:#eef6ff; box-shadow:0 0 0 2px #5198ec40 }
.banner-grid article a:first-child { display:flex; flex-direction:column; gap:4px; color:var(--ink) }
.banner-grid article span { font-size:.91rem }
.banner-grid article strong { color:var(--link); font-size:1.15rem; margin:1px 0 5px }
.banner-grid article small,.draw-items small,.draw-results small { color:var(--muted) }
.banner-grid .text-link { padding:8px 0 }
.draw-metrics,.draw-lists { display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); gap:16px; margin:18px 0 }
.draw-metrics>div { background:linear-gradient(124deg,#f0f7ff,#f2f6fd); border:none; font-size:.93rem }
.draw-metrics>div:nth-child(3) { background:linear-gradient(124deg,#fff5e0,#fff4f0) }
.draw-metrics>div:nth-child(4) { background:linear-gradient(124deg,#f5f0ff,#f6f2fd) }
.draw-metrics strong { font-size:clamp(1.27rem,2.2vw,2rem); line-height:1.4 }
.draw-lists { grid-template-columns:repeat(2,minmax(0,1fr)); gap:18px 32px }
.draw-lists h3,.draw-items h3 { font-size:1.08rem }
.draw-lists ul,.draw-history { list-style:none; padding:0; margin:10px 0 0 }
.draw-lists li { display:grid; grid-template-columns:7em minmax(0,1fr) minmax(2em,.4fr) minmax(4em,.5fr);
    gap:10px; align-items:center; padding:7px 0; font-size:.92rem }
.draw-lists .track { height:9px; margin:0 }
.draw-lists b,.draw-lists small { text-align:right; font-size:.89rem }
.draw-items summary,.draw-clock summary,.draw-results summary { cursor:pointer; padding:12px 0; font-weight:600; color:var(--link) }
.draw-items details,.draw-results details { border-top:1px solid var(--line) }
.draw-items h3 { display:flex; gap:3px 14px; flex-wrap:wrap; align-items:baseline; margin:20px 0 10px }
.draw-atlas { margin:4px 0 14px; gap:8px }
.draw-atlas a { display:flex; align-items:center; align-self:stretch; min-width:0; padding:10px; gap:8px; background:#f6faff; border:1px solid #e0eaf7; border-radius:14px }
.draw-atlas a:hover,.banner-grid article:hover { border-color:#6f9bcc }
.draw-thumb { display:grid; place-items:center; border-radius:50%; color:#3970ba; background:#dfedff center/cover no-repeat; flex:0 0 42px; height:42px; font-size:1.25rem }
.draw-thumb[style] { color:transparent }
.draw-atlas a strong,.draw-atlas a b,.draw-atlas a small { display:block; font-size:.93rem }
.draw-atlas a small { font-size:.81rem }
.draw-atlas a b { margin-left:auto; font-size:.88rem; color:#166d77 }
.draw-scroll { max-height:440px; overflow:auto }
.draw-history li { display:grid; align-items:center; grid-template-columns:1fr 1.5fr 1.65fr .7fr; gap:6px 14px; padding:10px; font-size:.93rem; border-top:1px solid var(--line) }
.draw-history li:nth-child(odd) { background:#f0f6ff }
.draw-history li span:last-child { text-align:right }
@media(max-width:920px) {
  .draw-metrics,.draw-lists { grid-template-columns:repeat(2,minmax(0,1fr)); gap:10px }
  .draw-lists { grid-template-columns:1fr }
  .draw-history li { grid-template-columns:1fr 1fr }
}
@media(max-width:580px) {
  .kibo-modes { width:100% }
  .kibo-modes a { flex:auto }
  .modes a { font-size:.88rem; padding:6px 3px }
  .modes a::before { display:none }
  .draw-metrics>div { padding:10px; font-size:.85rem }
  .draw-history li { grid-template-columns:1fr auto; padding:10px 3px; font-size:.87rem }
  .draw-history li span:nth-child(2),.draw-history li span:nth-child(3) { grid-column:1/-1 }
  .draw-history li span:last-child { grid-column:2; grid-row:1 }
  .draw-lists li { grid-template-columns:auto minmax(2em,1fr) minmax(3em,auto) 4em; gap:5px; font-size:.82rem }
  .draw-lists b,.draw-lists small { font-size:.8rem }
  .draw-dates { flex-direction:column; align-items:stretch }
  .draw-dates label { display:flex; justify-content:space-between }
  .draw-dates button { width:100% }
  .banners .hour-picks a { padding:9px 11px }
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
