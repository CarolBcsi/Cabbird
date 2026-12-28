#pragma once

#include "solitude.hpp"

#include <functional>
#include <string>
#include <string_view>

namespace kibo::web {

inline constexpr std::string_view reportStyles = R"css(:where(.report-data) h2,:where(.report-data) h3,:where(.report-data) p,:where(.report-data) fieldset,:where(.report-data) legend { margin:0 }
:where(.report-data) :is(img,.guide-pet) { object-fit:contain; vertical-align:middle; max-width:100% }
:where(.report-data) svg { display:block }
:where(.report-data) a { color:inherit; text-decoration:none }
:where(.report-data) button,:where(.report-data) a,:where(.report-data) summary,:where(.report-data) select,:where(.report-data) label[for] { touch-action:manipulation; cursor:pointer }
:where(.report-data) a:hover,:where(.report-data) summary:hover { color:var(--link); text-decoration:underline; text-underline-offset:4px }
:where(.report-data) a:focus-visible,:where(.report-data) input:focus-visible,:where(.report-data) summary:focus-visible,:where(.report-data) button:focus-visible,:where(.report-data) select:focus-visible,:where(.report-data) .trait-tabs input:focus-visible+label { outline:3px solid #175da6; outline-offset:3px }
:where(.report-data) :target { scroll-margin-top:12px }
:where(.report-data) :where(h1,h2,h3,td,th,p,span,strong,b) { overflow-wrap:anywhere }
:where(.report-data) h2 { font-size:0.992rem; line-height:1.35 }
:where(.report-data) h3 { font-size:0.8rem }
:where(.report-data) small { font-weight:500; font-size:0.68rem; color:var(--muted) }
:where(.report-data) .text-link,:where(.report-data) .tile-actions a,:where(.report-data) summary { font-weight:600; color:var(--link) }
:where(.report-data) .sr,:where(.report-data) .trait-tabs input { position:absolute; width:1px; height:1px; overflow:hidden; clip-path:inset(50%) }
:where(.report-data) .legend,:where(.report-data) .scope,:where(.report-data) .panel-title,:where(.report-data) .context,:where(.report-data) .tile-actions,:where(.report-data) .trait-scope,:where(.report-data) .grade-link,:where(.report-data) .pool,:where(.report-data) .match,:where(.report-data) .unlock { display:flex; align-items:center; gap:12px; flex-wrap:wrap }
:where(.report-data) .demo-link { display:inline-flex; align-items:center; justify-content:center; min-height:42px; padding:8px 15px;
  background:light-dark(#e8f4ff,#293b56); border:1px solid light-dark(#b8d8f3,#414451); border-radius:24px; font-size:0.72rem; font-weight:650; color:light-dark(#1c5587,#9fc4fd) }
:where(.report-data) .demo-link:hover { color:#fff; background:#225b97; text-decoration:none }
@media(max-width:780px) {
  :where(.report-data) .demo-link { font-size:0.664rem; padding-inline:10px }
}
:where(.report-data) .elem-tag { display:inline-block; border-radius:5px; background:light-dark(#e9f3ff,#292c38); color:light-dark(#234e7d,#9fc4fd); padding:0 4px }
:where(.report-data) .guide-pet { display:inline-block; width:var(--size); height:var(--size); background:center/contain no-repeat }
:where(.report-data) .text-link,:where(.report-data) .tile-actions a { display:inline-flex; align-items:center; min-height:36px }
:where(.report-data) .filters,:where(.report-data) .panel,:where(.report-data) .metric,:where(.report-data) .grade-link { background:var(--paperwhite); border:1px solid var(--line);
  border-radius:19px; box-shadow:var(--shadow) }
:where(.report-data) .filters { display:flex; align-items:center; flex-wrap:wrap; padding:17px 22px; gap:14px 20px }
:where(.report-data) form,:where(.report-data) form label,:where(.report-data) .segment { display:flex; align-items:center; flex-wrap:wrap; gap:10px }
:where(.report-data) form,:where(.report-data) button,:where(.report-data) .action,:where(.report-data) input,:where(.report-data) select,:where(.report-data) summary { font:inherit }
:where(.report-data) form label { color:var(--muted); font-weight:550; gap:8px }
:where(.report-data) form label,:where(.report-data) button,:where(.report-data) .action,:where(.report-data) .segment,:where(.report-data) select,:where(.report-data) input { font-size:0.752rem }
:where(.report-data) button,:where(.report-data) .action,:where(.report-data) input,:where(.report-data) select { padding:8px 14px; min-height:42px; min-width:0; max-width:100%;
  border:1px solid light-dark(#cbdcea,#414451); border-radius:10px; color:var(--ink); background:light-dark(#fff,#212229); font-weight:550 }
:where(.report-data) button,:where(.report-data) .action,:where(.report-data) .pager a[aria-current],:where(.report-data) .period a[aria-current],:where(.report-data) .trait-tabs input:checked+label {
  background:var(--blue); color:#fff; border-color:transparent; border-radius:10px }
:where(.report-data) button,:where(.report-data) .action { display:inline-flex; align-items:center; justify-content:center; font-weight:650; padding-inline:20px }
:where(.report-data) button:hover,:where(.report-data) .action:hover { background:#164b8c; text-decoration:none; color:white }
:where(.report-data) .cal .text-link,:where(.report-data) .lookup .text-link { font-size:0.72rem; padding:0 4px }
:where(.report-data) .segment { gap:4px; font-weight:600 }
:where(.report-data) .period { margin-left:auto; background:light-dark(#f0f5fa,#292c38); border-radius:13px; padding:4px }
:where(.report-data) .segment a,:where(.report-data) .segment summary,:where(.report-data) .pager a { padding:9px 17px; min-height:40px; line-height:1.5; border-radius:10px }
:where(.report-data) .segment a:hover,:where(.report-data) .pager a:hover,:where(.report-data) .match a:hover,:where(.report-data) .trait-tabs label:hover { background:light-dark(#e4f0fc,#293b56); color:light-dark(#18538d,#9fc4fd); text-decoration:none }
:where(.report-data) .segment a[aria-current] { font-weight:700 }
:where(.report-data) .source { width:100%; border-top:1px solid light-dark(#e2ebf2,#414451); padding-top:13px }
:where(.report-data) .source a[aria-current] { background:light-dark(#ddecff,#293b56); color:light-dark(#184e92,#9fc4fd) }
:where(.report-data) .precise[open] { flex-basis:100%; display:flex; flex-wrap:wrap; align-items:center }
:where(.report-data) .precise[open] summary { background:light-dark(#eef5fb,#292c38); width:fit-content }
:where(.report-data) summary { min-height:40px; padding:8px 0 }
:where(.report-data) .scope { padding:0 5px; gap:6px 16px }
:where(.report-data) .scope h2 { font-size:1.168rem }
:where(.report-data) .range { margin-left:auto; font-weight:600; color:light-dark(#364f6f,#9fc4fd) }
:where(.report-data) .selected { display:inline-flex; align-items:center; gap:6px; padding:4px 12px; background:light-dark(#fff,#212229); color:light-dark(#154f87,#9fc4fd);
  border:1px solid light-dark(#bdcfe2,#414451); border-radius:25px; font-size:0.736rem }
:where(.report-data) .overview { display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); gap:14px }
:where(.report-data) .metric { --hue:#336698; --tint:#e3f2ff; position:relative; isolation:isolate; padding:20px 22px;
  background:linear-gradient(125deg,light-dark(#fff,#212229) 10%,var(--tint)) }
:where(.report-data) .metric.aqua { --hue:#236b71; --tint:#dff9f2 }
:where(.report-data) .metric.lilac { --hue:#6448a3; --tint:#efeaff }
:where(.report-data) .metric.amber { --hue:#8a5322; --tint:#fff2d7 }
:where(.report-data) .metric h3 { color:var(--hue); font-size:0.792rem }
:where(.report-data) .metric p { font-weight:750; font-size:clamp(1.2rem,2.25vw,1.72rem); line-height:1.3; margin:8px 0 7px;
  letter-spacing:-.025em; text-shadow:0 0 8px #fff,0 1px white }
:where(.report-data) .metric span { color:light-dark(#455c74,#9fc4fd); font-size:0.688rem }
:where(.report-data) .metric :is(img,.guide-pet) { position:absolute; right:8px; top:4px; z-index:-1; width:24%; object-fit:contain }
:where(.report-data) .metric[aria-current] { border-color:light-dark(#7caadb,#414451); box-shadow:inset 0 0 0 1px #86b8e7 }
:where(.report-data) a.metric:hover { border-color:var(--hue); text-decoration:none; color:inherit }
:where(.report-data) .context { padding:0 4px; line-height:1.55; color:light-dark(#364f6c,#9fc4fd); gap:4px 22px }
:where(.report-data) .note { color:var(--muted); font-size:0.728rem; line-height:1.65 }
:where(.report-data) main>.note { margin-top:-9px; padding:0 4px }
:where(.report-data) .panel { padding:24px 26px; min-width:0 }
:where(.report-data) .panel-title { justify-content:space-between; gap:6px 12px; margin-bottom:18px }
:where(.report-data) .panel h2::before,:where(.report-data) .about h2::before { content:""; display:inline-block; background:#5e94d0; width:5px;
  height:1.04em; vertical-align:-.14em; margin-right:10px; border-radius:4px }
:where(.report-data) .panel-title span { font-size:0.704rem; color:var(--muted) }
:where(.report-data) .pair { display:grid; grid-template-columns:minmax(0,1.35fr) minmax(0,1fr); gap:18px }
:where(.report-data) .breakdown { display:grid; grid-template-columns:minmax(136px,31%) minmax(0,1fr); align-items:center; gap:22px }
:where(.report-data) .ring { width:100%; max-width:208px; aspect-ratio:1; margin:auto; border-radius:50%; display:grid; place-items:center }
:where(.report-data) .ring>div { display:flex; flex-direction:column; justify-content:center; align-items:center; width:74%; aspect-ratio:1;
  border-radius:50%; background:light-dark(white,#212229); font-size:0.688rem; text-align:center; color:var(--muted) }
:where(.report-data) .ring b { color:var(--ink); font-size:0.984rem; max-width:92% }
:where(.report-data) table { border-collapse:collapse; width:100%; font-size:0.72rem }
:where(.report-data) td,:where(.report-data) th { text-align:right; border-bottom:1px solid light-dark(#e3ecf4,#414451); padding:9px 4px; font-weight:500 }
:where(.report-data) th:first-child { text-align:left }
:where(.report-data) thead th { color:light-dark(#4b637e,#9fc4fd); font-size:0.656rem; font-weight:600 }
:where(.report-data) th a { color:var(--link); font-weight:600; display:inline-block }
:where(.report-data) .dot { display:inline-block; width:10px; height:10px; background:var(--color); border-radius:50%; margin-right:6px }
:where(.report-data) .pair .note { margin-top:14px }
:where(.report-data) .bars { display:grid; gap:13px; margin:24px 0 21px }
:where(.report-data) .bars>div { display:grid; grid-template-columns:3.6rem minmax(25px,1fr) minmax(2.4rem,auto) 3.28rem;
  align-items:center; gap:10px; font-size:0.72rem }
:where(.report-data) .bars>div>*:nth-child(n+3) { text-align:right }
:where(.report-data) .track { background:light-dark(#edf3f8,#292c38); border-radius:8px; overflow:hidden; height:12px }
:where(.report-data) .track>* { display:block; height:100%; border-radius:inherit; background:linear-gradient(90deg,#5084c9,light-dark(#7bc4d5,#293b56)) }
:where(.report-data) .bars>div:first-child .track>div { background:light-dark(#a9bbce,#293b56) }
:where(.report-data) .empty { padding:25px 12px; text-align:center; border-radius:12px; background:light-dark(#f5f9fc,#212229) }
:where(.report-data) .empty p { color:var(--muted); margin-top:5px; font-size:0.736rem }

:where(.report-data) .prism { background:linear-gradient(light-dark(#fff,#212229),light-dark(#fff,#212229)) padding-box,
  linear-gradient(105deg,light-dark(#8fc7df,#293b56),light-dark(#a4dcd2,#233d3a),light-dark(#e4cd9d,#45362c),light-dark(#e8a0be,#45362c),light-dark(#b1abe7,#39344e)) border-box; border:2px solid transparent }
:where(.report-data) .prism h2::before { background:linear-gradient(#3882dc,#51ae9d,light-dark(#e7ad55,#45362c),#e77bad,#9572ce) }
:where(.report-data) .pool { gap:7px; margin-bottom:16px }
:where(.report-data) .pool strong { margin-right:4px }
:where(.report-data) .pool span { padding:5px 10px; border-radius:9px; background:light-dark(#f1edff,#292c38); color:light-dark(#5c4397,#c2adfc); font-size:0.736rem }
:where(.report-data) .pool small { margin-left:auto }
:where(.report-data) .unlock { background:linear-gradient(108deg,light-dark(#eff8ff,#212229),light-dark(#f3f2fe,#292c38)); padding:16px 24px; gap:24px; border-radius:15px }
:where(.report-data) .unlock h3 { font-size:0.864rem }
:where(.report-data) .unlock p { font-size:0.728rem; color:var(--muted); margin:5px 0 12px }
:where(.report-data) .trait-scope { gap:7px 18px }
:where(.report-data) .trait-scope strong { font-size:0.832rem }
:where(.report-data) .trait-scope span { color:var(--muted); font-size:0.72rem; margin-right:auto }
:where(.report-data) .trait-tabs { display:flex; position:relative; min-inline-size:0; border:0; padding:0; gap:7px; flex-wrap:wrap;
  margin-top:14px }
:where(.report-data) .trait-tabs label { background:light-dark(#f2f5fa,#212229); line-height:1.6; padding:9px 18px; font-size:0.752rem;
  font-weight:600; text-align:center; border-radius:10px }
:where(.report-data) .trait-content { display:none; flex-basis:100%; margin-top:9px; order:1; min-width:0 }
:where(.report-data) .trait-tabs input:checked+label+.trait-content { display:block }
:where(.report-data) .traits { display:grid; margin:10px 0; font-size:0.752rem }
:where(.report-data) .traits>div { display:grid; align-items:center; gap:6px 26px;
  grid-template-columns:minmax(110px,1.3fr) minmax(78px,.8fr) minmax(115px,2.8fr) minmax(78px,.75fr);
  padding:11px 15px; border-bottom:1px solid light-dark(#e6edf3,#414451); text-align:right }
:where(.report-data) .trait-head { color:var(--muted); font-size:0.704rem; font-weight:600 }
:where(.report-data) .traits>div>span:first-child { text-align:left }
:where(.report-data) .trait small { margin-left:12px }
)css"
R"css(:where(.report-data) .trait>span:nth-child(3) { display:grid; grid-template-columns:minmax(0,1fr) 3.68rem; align-items:center; gap:12px }
:where(.report-data) .trait .track>i { background:linear-gradient(100deg,#548bd5,light-dark(#77bfba,#233d3a) 38%,light-dark(#e8b574,#45362c) 62%,#ca8cc6) }
:where(.report-data) .suppressed { grid-column:2/-1; font-size:0.72rem; color:var(--muted) }
:where(.report-data) .grade-link { padding:10px 24px; gap:4px 14px }
:where(.report-data) .grade-link strong { color:var(--link); margin-left:auto }
:where(.report-data) .grades { display:grid; grid-template-columns:repeat(9,minmax(0,1fr)); margin-top:12px; gap:10px }
:where(.report-data) .grades>div { display:flex; flex-direction:column; align-items:center; gap:6px; font-size:0.76rem;
  --badge:#5b7696; text-align:center }
:where(.report-data) .grades b { font-size:0.92rem; color:var(--badge) }
:where(.report-data) .grades span { font-size:0.704rem; color:var(--muted) }
:where(.report-data) .grades>div:nth-child(n+4) { --badge:#147974 }
:where(.report-data) .grades>div:nth-child(n+6) { --badge:#6656ad }
:where(.report-data) .grades>div:nth-child(n+7) { --badge:#a45826 }
:where(.report-data) .grades>div:last-child { --badge:#b13b66 }
:where(.report-data) .grades .track { height:95px; width:30px; display:flex; align-items:end }
:where(.report-data) .grades .track>div { width:100%; height:var(--share); background:var(--badge); opacity:.78 }
:where(.report-data) .legend { color:var(--muted); font-size:0.704rem; gap:6px 18px }
:where(.report-data) .legend span:first-child { margin-right:auto; color:var(--ink); font-weight:600 }
:where(.report-data) .legend i { width:10px; height:10px; margin-right:6px; border-radius:3px; display:inline-block }
:where(.report-data) .chart { display:grid; grid-template-columns:repeat(30,minmax(0,1fr)); align-items:stretch; gap:5px;
  height:175px; border-bottom:1px solid light-dark(#afc4dc,#414451); margin:18px 16px 34px 2px;
  background:repeating-linear-gradient(0deg,light-dark(#deebf6,#293b56) 0 1px,transparent 1px 25%) }
:where(.report-data) .chart>* { position:relative }
:where(.report-data) .chart a { display:flex; flex-direction:column-reverse }
:where(.report-data) .chart i:last-child { border-radius:6px 6px 0 0 }
:where(.report-data) .chart a:hover { background:light-dark(#dbeeff,#293b56) }
:where(.report-data) .gap,:where(.report-data) .key-gap { background:repeating-linear-gradient(130deg,light-dark(#edf2f7,#292c38) 0 2px,light-dark(#f9fbfc,#212229) 2px 7px) }
:where(.report-data) .axis { display:flex; justify-content:space-between; align-items:center; font-size:0.64rem;
  color:var(--muted); margin:4px 8px 8px 0 }
:where(.report-data) .axis span { white-space:nowrap }
:where(.report-data) .chart { margin-bottom:0 }
:where(.report-data) .range,:where(.report-data) .trait-scope,:where(.report-data) .legend { font-variant-numeric:tabular-nums }
:where(.report-data) .panel .no-art { vertical-align:middle }
:where(.report-data) .daily { padding-top:5px }
:where(.report-data) .lookup,:where(.report-data) .tile-facts { display:flex; align-items:center; gap:10px 16px; flex-wrap:wrap }
:where(.report-data) .lookup input { width:min(17.6rem,100%) }
:where(.report-data) .atlas { background:linear-gradient(light-dark(#fffffff0,#212229),light-dark(#fffffff0,#212229)),var(--paper) center/cover }
:where(.report-data) .atlas .note { margin:14px 0 }
:where(.report-data) .tiles { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:14px }
:where(.report-data) .tile { min-width:0; border:1px solid light-dark(#d9e5ee,#414451); border-radius:16px; background:light-dark(#ffffffde,#212229); padding:13px 17px 6px;
  box-shadow:0 2px 6px #345b8b06 }
:where(.report-data) .pet { display:flex; align-items:center; flex-wrap:wrap; gap:8px 14px; border-radius:10px }
:where(.report-data) .pet:hover strong { color:var(--link) }
:where(.report-data) .avatar { position:relative; display:grid; place-items:center; width:72px; height:72px;
  border-radius:50%; background:radial-gradient(light-dark(#fff,#212229),light-dark(#dcedff,#293b56)) }
:where(.report-data) .avatar :is(img,.guide-pet) { width:66px; height:66px }
:where(.report-data) .no-art { width:40px; color:var(--muted); font-size:1.28rem; display:inline-flex; justify-content:center }
:where(.report-data) .rank { position:absolute; top:-3px; left:-4px; min-width:23px; line-height:23px; padding-inline:4px;
  border-radius:9px; background:light-dark(#d9e7f4,#293b56); color:light-dark(#304e72,#9fc4fd); font-size:0.632rem; font-weight:750; text-align:center }
:where(.report-data) .tile:first-child .rank { background:light-dark(#ffe6aa,#45362c); color:light-dark(#7e4a11,#f4c285) }
:where(.report-data) .pet-name { display:grid; gap:3px; min-width:0 }
:where(.report-data) .pet-name strong { font-size:0.848rem }
:where(.report-data) .pet-name>span { font-size:0.64rem; color:var(--muted) }
:where(.report-data) .element { margin-right:2px }
:where(.report-data) .pet-n { margin-left:auto; font-size:0.936rem }
:where(.report-data) .tile-facts { padding:9px 0; gap:3px 13px; font-size:0.704rem; color:light-dark(#3d5977,#9fc4fd) }
:where(.report-data) .tile-actions { border-top:1px solid var(--line); font-size:0.704rem; justify-content:space-between; gap:0 7px }
:where(.report-data) .pager { justify-content:center; gap:5px; margin-top:16px; font-size:0.752rem }
:where(.report-data) .pager a { padding-inline:13px; min-width:40px; text-align:center }
:where(.report-data) .more { margin-top:14px }
:where(.report-data) .match { gap:10px }
:where(.report-data) .match a { display:flex; align-items:center; gap:6px; padding:7px; border-radius:10px; background:light-dark(#eff5fb,#292c38) }
:where(.report-data) .about { background:linear-gradient(105deg,light-dark(#fffffff7,#212229) 25%,light-dark(#ffffffcf,#212229)),var(--sky) center/cover }
:where(.report-data) .about h3 { margin:17px 0 5px }
:where(.report-data) .about p { color:light-dark(#3f5671,#9fc4fd); max-width:72em; font-size:0.752rem; line-height:1.9 }
:where(.report-data) .about details { margin-top:8px }
@media(min-width:1000px) {
  :where(.report-data) .trait-tabs label { min-width:130px }
}
@media(max-width:1160px) {
  :where(.report-data) .breakdown { gap:13px; grid-template-columns:minmax(120px,29%) minmax(0,1fr) }
  :where(.report-data) .pair { grid-template-columns:minmax(0,1.4fr) minmax(0,1fr); gap:14px }
  :where(.report-data) .metric { padding:18px }
  :where(.report-data) .panel { padding:20px }
  :where(.report-data) .tile { padding-inline:13px }
  :where(.report-data) .pet { gap:8px }
  :where(.report-data) .tiles { grid-template-columns:repeat(2,minmax(0,1fr)) }
}
@media(max-width:1010px) {
  :where(.report-data) .period { margin-left:0 }
  :where(.report-data) .pair { grid-template-columns:minmax(0,1fr) }
  :where(.report-data) .breakdown { grid-template-columns:minmax(130px,35%) minmax(0,1fr); gap:22px }
  :where(.report-data) .overview { grid-template-columns:repeat(2,minmax(0,1fr)) }
  :where(.report-data) .metric { padding:19px 22px }
  :where(.report-data) .metric :is(img,.guide-pet) { right:16px; top:8px }
}
@media(max-width:760px) {
  :where(.report-data) .segment a,:where(.report-data) .segment summary { padding:9px 12px }
  :where(.report-data) .filters { padding:14px }
  :where(.report-data) .filters form,:where(.report-data) .lookup { width:100%; gap:10px }
  :where(.report-data) form label { display:grid; gap:4px }
  :where(.report-data) form { align-items:end }
  :where(.report-data) .filters form label,:where(.report-data) .lookup label { flex:1 1 auto }
  :where(.report-data) .panel { padding:18px }
  :where(.report-data) .scope h2 { font-size:1.008rem }
  :where(.report-data) .range { font-size:0.704rem }
  :where(.report-data) .metric { padding:16px }
  :where(.report-data) .overview { gap:10px }
  :where(.report-data) .trait small { display:block; margin-left:0 }
  :where(.report-data) .traits>div { gap:8px; padding:9px 3px }
  :where(.report-data) .chart { height:134px; gap:3px; margin-right:17px }
  :where(.report-data) .tiles { grid-template-columns:minmax(0,1fr) }
  :where(.report-data) .tile { padding:12px 16px 6px }
  :where(.report-data) .pet { gap:10px }
  :where(.report-data) .grades { grid-template-columns:1fr; gap:8px }
  :where(.report-data) .grades>div { flex-direction:row; display:grid; align-items:center; gap:10px;
    grid-template-columns:2.24rem minmax(30px,1fr) minmax(2.8rem,auto) 3.4rem; text-align:right }
  :where(.report-data) .grades b { text-align:left; font-size:0.816rem }
  :where(.report-data) .grades .track { height:12px; width:100% }
  :where(.report-data) .grades .track>div { width:var(--share); height:100% }
  :where(.report-data) .chart i:last-child { border-radius:3px 3px 0 0 }
  :where(.report-data) .grade-link { padding:12px }
  :where(.report-data) .unlock { padding:14px; gap:12px; flex-wrap:nowrap }
  :where(.report-data) .unlock :is(img,.guide-pet) { width:65px; height:65px }
}

@media(max-width:595px) {
  :where(.report-data) .filters,:where(.report-data) .panel,:where(.report-data) .grade-link { border-radius:15px; padding:15px }
  :where(.report-data) .filters { gap:10px }
  :where(.report-data) .cal label:nth-of-type(2) { flex-basis:48% }
  :where(.report-data) .cal button,:where(.report-data) .lookup button { flex-grow:1 }
  :where(.report-data) .period { width:100%; justify-content:stretch; display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); text-align:center }
  :where(.report-data) .segment a,:where(.report-data) .segment summary { padding:10px 5px; font-size:0.68rem }
  :where(.report-data) .source { gap:3px; justify-content:space-between }
  :where(.report-data) .source a { flex:1 0 auto; text-align:center }
  :where(.report-data) .precise { flex-basis:100% }
  :where(.report-data) .source summary { width:100%; text-align:center; min-height:36px; padding:6px 10px }
  :where(.report-data) .precise .segment { width:100%; gap:3px }
  :where(.report-data) .precise[open] summary { width:100% }
  :where(.report-data) .source .precise a { flex-basis:28% }
  :where(.report-data) .range { flex-basis:100%; font-size:0.704rem; margin:0 }
  :where(.report-data) .scope { gap:4px 12px }
  :where(.report-data) .metric { padding:13px; border-radius:15px }
  :where(.report-data) .metric h3 { font-size:0.704rem; max-width:80% }
  :where(.report-data) .metric p { font-size:1.072rem; margin:6px 0 }
  :where(.report-data) .metric :is(img,.guide-pet) { width:29px; height:29px; right:5px; top:7px }
  :where(.report-data) .metric span,:where(.report-data) .metric small { font-size:0.632rem }
  :where(.report-data) .metric:nth-child(n+3) h3 { max-width:none }
  :where(.report-data) .context { font-size:0.736rem; flex-direction:column; align-items:flex-start }
  :where(.report-data) main>.note { margin-top:-4px }
  :where(.report-data) .panel-title { margin-bottom:12px }
  :where(.report-data) .panel h2 { font-size:0.896rem }
  :where(.report-data) .breakdown { grid-template-columns:1fr; gap:10px }
  :where(.report-data) .ring { max-width:170px }
  :where(.report-data) td,:where(.report-data) th { font-size:0.64rem; padding:8px 3px }
  :where(.report-data) thead th { font-size:0.616rem }
  :where(.report-data) .dot { width:8px; height:8px; margin-right:4px }
  :where(.report-data) .bars>div { grid-template-columns:3.2rem minmax(22px,1fr) minmax(2.4rem,auto) 2.8rem; gap:6px; font-size:0.656rem }
  :where(.report-data) .trait-tabs { gap:3px }
  :where(.report-data) .trait-tabs label { padding:10px 2px; font-size:0.672rem; flex:1 0 auto }
  :where(.report-data) .trait-content { width:100% }
  :where(.report-data) .traits>div { grid-template-columns:minmax(62px,1fr) minmax(48px,.8fr) minmax(60px,1fr) minmax(56px,1fr);
    font-size:0.672rem; padding:8px 0; gap:3px }
  :where(.report-data) .trait small { font-size:0.584rem }
  :where(.report-data) .trait>span:nth-child(3) { grid-template-columns:1fr; gap:3px }
  :where(.report-data) .trait>span:nth-child(3) .track { order:2; height:5px }
  :where(.report-data) .unlock { padding:12px; gap:6px; align-items:flex-start }
  :where(.report-data) .unlock :is(img,.guide-pet) { width:45px; height:45px }
  :where(.report-data) .unlock .action { padding-inline:10px; font-size:0.68rem }
  :where(.report-data) .grade-link :is(img,.guide-pet) { width:36px; height:36px }
  :where(.report-data) .lookup label:first-child { flex-basis:100% }
  :where(.report-data) .lookup input { width:100% }
  :where(.report-data) .lookup select,:where(.report-data) .cal select,:where(.report-data) input[type=date] { width:100%; font-size:0.752rem }
  :where(.report-data) input,:where(.report-data) select { font-size:0.8rem; padding-inline:9px }
  :where(.report-data) .pager { gap:4px }
  :where(.report-data) .pager a { min-width:35px; padding-inline:6px }
  :where(.report-data) .legend span:first-child { flex-basis:100% }
  :where(.report-data) .chart { margin:14px 16px 28px 10px; height:116px; gap:2px }
  :where(.report-data) .axis { font-size:0.576rem; margin-right:4px }
  :where(.report-data) .chart { margin-bottom:0 }
  :where(.report-data) .daily table { table-layout:fixed }
  :where(.report-data) .daily th:first-child { width:20% }
  :where(.report-data) .daily td,:where(.report-data) .daily th { font-size:0.608rem; padding:7px 2px }
)css"
R"css(  :where(.report-data) .pool small { width:100% }
}
@media(max-width:390px) {
  :where(.report-data) .metric { padding:11px }
  :where(.report-data) .metric p { font-size:0.96rem }
  :where(.report-data) .metric :is(img,.guide-pet) { width:24px; height:24px; top:9px }
  :where(.report-data) .panel,:where(.report-data) .filters { padding:12px }
  :where(.report-data) .segment a { font-size:0.648rem }
  :where(.report-data) .trait-tabs label { font-size:0.632rem }
  :where(.report-data) .traits>div { font-size:0.632rem }
  :where(.report-data) .unlock :is(img,.guide-pet) { display:none }
  :where(.report-data) .lookup label { min-width:0 }
  :where(.report-data) .legend { gap:4px 10px; font-size:0.632rem }
  :where(.report-data) .bars>div { grid-template-columns:2.8rem minmax(14px,1fr) minmax(1.6rem,auto) 2.56rem; font-size:0.624rem }
}
:where(.report-data) .precise[open] .segment { padding-top:6px }
:where(.report-data) .legend b { color:light-dark(#304d75,#9fc4fd); font-weight:600 }
:where(.report-data) .brief { display:flex; gap:10px 16px; flex-wrap:wrap }
:where(.report-data) .brief a { position:relative; padding:17px 20px; min-width:0; flex:1 1 245px; border-radius:16px;
  background:linear-gradient(105deg,light-dark(#fffffffa,#212229),light-dark(#f7fbfff0,#212229)); color:light-dark(#365476,#9fc4fd); border:1px solid light-dark(#d5e4f0,#414451); font-size:0.72rem }
:where(.report-data) .brief a:hover { border-color:light-dark(#89b3dc,#414451) }
:where(.report-data) .brief a:has(:is(img,.guide-pet)) { padding-right:82px }
:where(.report-data) .brief :is(img,.guide-pet) { position:absolute; right:15px; bottom:14px }
:where(.report-data) .brief small { display:block; margin-bottom:4px }
:where(.report-data) .brief b { margin-right:11px; color:light-dark(#245c92,#9fc4fd); font-size:0.944rem }
:where(.report-data) .brief a:first-child b { color:light-dark(#7043a3,#c2adfc) }
:where(.report-data) .brief a:nth-child(2) b { color:light-dark(#18756d,#82ddc0) }
:where(.report-data) .overview.big p { font-size:clamp(0.88rem,1.4vw,1.24rem); line-height:1.5 }
:where(.report-data) .overview.big .metric :is(img,.guide-pet) { height:36px; width:36px; top:10px }
:where(.report-data) .breakdown,:where(.report-data) .daily { container-type:inline-size }
:where(.report-data) .ring b { font-size:clamp(0.76rem,1.4vw,1.008rem) }
:where(.report-data) .breakdown:has(td.large-n) { grid-template-columns:1fr }
:where(.report-data) .breakdown:has(td.large-n) .ring { max-width:204px }
:where(.report-data) .breakdown:has(td.large-n) .ring b { font-size:0.752rem }
:where(.report-data) .lookup input { width:min(13.6rem,100%) }
@media(min-width:761px) {
  :where(.report-data) .lookup label { flex-wrap:nowrap; white-space:nowrap; min-width:0 }
  :where(.report-data) .lookup input { width:13.6rem; min-width:0; flex:1 1 auto }
  :where(.report-data) .cal,:where(.report-data) .lookup { row-gap:10px }
}
@media(max-width:1130px) {
  :where(.report-data) .overview.big { grid-template-columns:repeat(2,minmax(0,1fr)) }
  :where(.report-data) .overview.big p { font-size:1.12rem }
  :where(.report-data) .overview.big .metric :is(img,.guide-pet) { right:10px }
  :where(.report-data) .brief { gap:10px }
}
@media(max-width:850px) {
  :where(.report-data) .brief a { flex-basis:210px; padding:13px 16px }
  :where(.report-data) .brief a:has(:is(img,.guide-pet)) { padding-right:12px }
  :where(.report-data) .brief :is(img,.guide-pet) { width:36px; height:36px; top:4px; right:7px }
}
@media(max-width:595px) {
  :where(.report-data) .overview.big { grid-template-columns:1fr }
  :where(.report-data) .overview.big .metric { display:grid; grid-template-columns:1fr auto; align-items:baseline;
    column-gap:9px; padding:14px }
  :where(.report-data) .overview.big .metric h3 { max-width:none; grid-column:1/-1 }
  :where(.report-data) .overview.big .metric p { font-size:1.024rem; margin:3px 0 }
  :where(.report-data) .overview.big .metric :is(img,.guide-pet) { width:29px; height:29px; right:14px; top:6px }
  :where(.report-data) .overview.big .metric span { grid-column:1/-1 }
  :where(.report-data) .brief { gap:6px }
  :where(.report-data) .brief a { padding:10px 15px; font-size:0.68rem }
  :where(.report-data) .brief small { margin-bottom:0 }
  :where(.report-data) .brief :is(img,.guide-pet) { top:10px; width:39px; height:39px }
  :where(.report-data) .precise[open] summary { min-height:38px }
  :where(.report-data) .type-head { font-size:0.64rem }
  :where(.report-data) .trait-head { line-height:1.3 }
}
@container(max-width:950px) {
  :where(.report-data) .daily table { display:block; table-layout:auto }
  :where(.report-data) .daily thead,:where(.report-data) .breakdown:has(td.large-n) thead { position:absolute; width:1px; overflow:hidden; clip-path:inset(50%); white-space:nowrap }
  :where(.report-data) .daily tbody,:where(.report-data) .breakdown:has(td.large-n) tbody { display:grid; gap:8px }
  :where(.report-data) .daily tr,:where(.report-data) .breakdown:has(td.large-n) tr { display:grid; grid-template-columns:1fr 1fr;
    border-bottom:1px solid var(--line); padding-bottom:6px; gap:2px 8px }
  :where(.report-data) .daily th:first-child,:where(.report-data) .breakdown:has(td.large-n) th:first-child { grid-column:1/-1; width:auto; font-size:0.72rem }
  :where(.report-data) .daily td,:where(.report-data) .daily th,:where(.report-data) .breakdown:has(td.large-n) td,:where(.report-data) .breakdown:has(td.large-n) th {
    text-align:left; font-size:0.672rem; padding:3px 0; border:none }
  :where(.report-data) .daily td::before,:where(.report-data) .breakdown:has(td.large-n) td::before { content:attr(data-head); display:block; color:var(--muted); font-size:0.624rem }
  :where(.report-data) .daily a { min-height:30px }
}
@container(max-width:385px) {
  :where(.report-data) .breakdown thead { position:absolute; width:1px; overflow:hidden; clip-path:inset(50%); white-space:nowrap }
  :where(.report-data) .breakdown tbody { display:grid; gap:9px }
  :where(.report-data) .breakdown tr { display:grid; grid-template-columns:1fr .8fr 1fr; gap:3px 8px; border-bottom:1px solid var(--line) }
  :where(.report-data) .breakdown th { grid-column:1/-1 }
  :where(.report-data) .breakdown td,:where(.report-data) .breakdown th { padding:3px 0; text-align:left; border:none; font-size:0.68rem }
  :where(.report-data) .breakdown td::before { content:attr(data-head); display:block; color:var(--muted); font-size:0.608rem }
}


@media(max-width:1160px) {
  :where(.report-data) .grades.large-grades { grid-template-columns:1fr; gap:9px }
  :where(.report-data) .grades.large-grades>div { flex-direction:row; display:grid; align-items:center; gap:8px;
    grid-template-columns:2.08rem minmax(24px,1fr) minmax(4.8rem,auto) 3.2rem; text-align:right }
  :where(.report-data) .large-grades b { text-align:left; font-size:0.8rem }
  :where(.report-data) .large-grades .track { height:12px; width:100% }
  :where(.report-data) .large-grades .track>div { width:var(--share); height:100% }
}
@media(max-width:760px) {
  :where(.report-data) .large-traits>.trait-head { display:none }
  :where(.report-data) .large-traits>.trait { grid-template-columns:minmax(90px,1.15fr) 1fr 1fr; gap:6px; padding-block:11px;
    text-align:left; align-items:start; font-size:0.664rem }
  :where(.report-data) .large-traits>.trait span:first-child { grid-column:1/-1 }
  :where(.report-data) .large-traits>.trait span small { display:inline; margin-left:9px }
  :where(.report-data) .large-traits>.trait>span:nth-child(3) { grid-template-columns:1fr; gap:0 }
  :where(.report-data) .large-traits>.trait>span:nth-child(3) .track { order:2; height:5px }
  :where(.report-data) .large-traits [data-head]::before { display:block; content:attr(data-head); font-size:0.6rem; color:var(--muted) }
  :where(.report-data) .large-traits .suppressed { grid-column:1/-1 }
  :where(.report-data) .lookup { align-items:flex-end }
}

:where(.report-data) .compare,:where(.report-data) .tiers>div,:where(.report-data) .level { display:flex; align-items:center; flex-wrap:wrap; gap:6px 12px }
:where(.report-data) .compare { justify-content:space-between; font-size:0.768rem; color:light-dark(#354f6d,#9fc4fd); padding:0 4px }
:where(.report-data) .tiers,:where(.report-data) .heat,:where(.report-data) .heat .row { display:grid; gap:8px; margin:16px 0 }
:where(.report-data) .tiers { grid-template-columns:repeat(5,minmax(0,1fr)); margin-bottom:0 }
:where(.report-data) .tiers>div { justify-content:space-between; background:light-dark(#f3f8fd,#212229); border:1px solid light-dark(#dceaf7,#414451); border-radius:14px; padding:15px; font-size:0.752rem }
:where(.report-data) .tiers .track { width:100%; height:7px }
:where(.report-data) .tiers span:last-child { color:var(--muted); font-size:0.72rem }
:where(.report-data) .heat .row { grid-template-columns:4.48rem repeat(9,minmax(0,1fr)); margin:0; align-items:stretch }
:where(.report-data) .heat .row>b { align-self:center }
:where(.report-data) .level { font-size:0.72rem; flex-direction:column; padding:8px 0; border-radius:9px; gap:2px;
  background:rgb(55 134 186 / var(--strength)); color:light-dark(#163c5c,#9fc4fd); font-variant-numeric:tabular-nums }
:where(.report-data) .level.peak { box-shadow:inset 0 0 0 2px #1c669f }
@media(max-width:1010px) {
  :where(.report-data) .heat .row { gap:5px; grid-template-columns:3.84rem repeat(9,minmax(0,1fr)) }
  :where(.report-data) .level { font-size:0.624rem }
  :where(.report-data) .tiers { gap:6px }
  :where(.report-data) .tiers>div { padding:11px }
}
@media(max-width:850px) {
  :where(.report-data) .heat { grid-template-columns:repeat(2,minmax(0,1fr)); gap:16px }
  :where(.report-data) .heat .row { grid-template-columns:repeat(3,minmax(0,1fr)); gap:4px }
  :where(.report-data) .heat .row>b { grid-column:1/-1 }
  :where(.report-data) .level { font-size:0.688rem; padding:5px 0 }
  :where(.report-data) .tiers { grid-template-columns:1fr }
  :where(.report-data) .tiers>div { display:grid; gap:8px; grid-template-columns:4rem minmax(45px,1fr) auto auto; padding:6px 12px }
  :where(.report-data) .tiers .track { grid-row:1; grid-column:2 }
  :where(.report-data) .tiers>div span:last-child { min-width:5.6rem; text-align:right }
}
@media(max-width:595px) {
  :where(.report-data) .tiers>div { gap:4px 8px; grid-template-columns:1fr auto; padding:8px 12px }
  :where(.report-data) .tiers>div span { text-align:right }
  :where(.report-data) .tiers .track { grid-row:2; grid-column:1 }
  :where(.report-data) .heat { gap:12px 8px }
  :where(.report-data) .level { font-size:0.624rem }
}
@media(max-width:480px) {
  :where(.report-data) .heat { grid-template-columns:1fr }
  :where(.report-data) .level { font-size:0.696rem; display:flex; flex-direction:row; justify-content:space-evenly; gap:0 3px }
}
:where(.report-data) .wide-bands { gap:7px; margin-block:12px }
:where(.report-data) .wide-bands>div { grid-template-columns:4.16rem minmax(10px,1fr) minmax(2.4rem,auto) 3.2rem }
@media(max-width:595px) {
  :where(.report-data) .wide-bands>div { grid-template-columns:3.56rem minmax(10px,1fr) minmax(1.6rem,auto) 2.96rem }
}
:where(.report-data) .variants { margin-bottom:12px }
:where(.report-data) .variants a { background:light-dark(#f0f5fb,#292c38); font-size:0.752rem }
:where(.report-data) .variants a[aria-current] { background:var(--link); color:white }
@media(max-width:595px) {
  :where(.report-data) .variants { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); text-align:center }
  :where(.report-data) .variants a { font-size:0.672rem }
}


:where(.report-data) .modes { display:grid; grid-template-columns:1fr 1fr; gap:5px; width:100%; padding:5px;
  border-radius:17px; background:light-dark(#edf4fe,#292c38) }
:where(.report-data) .modes a { display:grid; place-items:center; min-height:47px; font-size:0.848rem; font-weight:bold; color:light-dark(#496888,#9fc4fd);
  border-radius:13px }
:where(.report-data) .modes a[aria-current] { background:linear-gradient(105deg,#155ca8,#2270b8); color:white;
  box-shadow:0 3px 7px #19518b21 }
:where(.report-data) .modes a:last-child[aria-current] { background:linear-gradient(105deg,#534892,#7654ab) }
:where(.report-data) .modes a:hover { text-decoration:none; box-shadow:inset 0 0 0 2px #92c2ef }
:where(.report-data) .breeder { border-left:4px solid #8972c5 }
:where(.report-data) .incubator { display:flex; gap:14px; flex-wrap:wrap; align-items:end }
:where(.report-data) .incubator label { display:grid; gap:6px; min-width:0; flex:1 1 255px; color:var(--muted); font-weight:600 }
:where(.report-data) .incubator select { width:100%; min-width:0; color:var(--ink); text-overflow:ellipsis }
:where(.report-data) .incubator button { background:#6852a2 }
:where(.report-data) .incubator .text-link { align-self:end; padding:10px 2px }
:where(.report-data) .brood { padding-top:14px }
:where(.report-data) .brood summary { padding-block:3px }
:where(.report-data) .match a[aria-current] { box-shadow:inset 0 0 0 2px #6d55a3 }
:where(.report-data) .egg-row,:where(.report-data) .egg-head { display:grid; grid-template-columns:minmax(7.36rem,2.3fr) repeat(4,minmax(0,1fr));
  align-items:center; gap:8px; border-bottom:1px solid var(--line); padding:12px;
  font-variant-numeric:tabular-nums; text-align:right }
)css"
R"css(:where(.report-data) .egg-head { font-size:0.72rem; font-weight:600; color:light-dark(#46617c,#9fc4fd); background:light-dark(#f3f7fc,#212229); margin-top:10px }
:where(.report-data) .egg-row strong,:where(.report-data) .egg-head span:first-child { text-align:left }
:where(.report-data) .egg-row b { color:light-dark(#674391,#c2adfc) }
:where(.report-data) .egg-row:hover,:where(.report-data) .egg-row[aria-current] { background:light-dark(#f4f1fc,#292c38); color:light-dark(#513983,#c2adfc); text-decoration:none }
:where(.report-data) .egg-row[aria-current] { box-shadow:inset 4px 0 #7654ab }
:where(.report-data) .results summary { padding:14px 0 }
:where(.report-data) .eggbook .lookup label { min-width:0 }
:where(.report-data) .eggbook summary { margin-block:12px }
:where(.report-data) .egg-grid { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:12px; margin-block:12px 6px }
:where(.report-data) .egg-tile { border-radius:16px; border:1px solid var(--line); padding:15px; background:linear-gradient(150deg,light-dark(#fbfdff,#212229) 20%,light-dark(#eff6ff,#212229));
  display:flex; flex-direction:column; gap:6px; line-height:1.5 }
:where(.report-data) .egg-tile strong { font-size:0.816rem }
:where(.report-data) .egg-tile small { font-size:0.672rem }
:where(.report-data) .egg-tile>span { font-size:0.736rem; color:var(--muted) }
:where(.report-data) .egg-tile .yield { color:light-dark(#574187,#c2adfc); margin-top:auto; padding-top:7px; font-weight:600 }
:where(.report-data) .egg-tile:hover,:where(.report-data) .egg-tile[aria-current] { background:light-dark(#f4f0fd,#292c38); border-color:#8c7ecf;
  box-shadow:0 3px 12px #6a549317; text-decoration:none; color:var(--ink) }
:where(.report-data) .fledglings { display:flex; flex-wrap:wrap; gap:6px; align-items:center }
:where(.report-data) .fledglings:empty { display:none }
:where(.report-data) .fledglings>span { border-radius:50%; height:36px; width:36px; background:light-dark(#e6eff9,#292c38); display:grid; place-items:center }
@media(max-width:980px) {
 :where(.report-data) .egg-grid { grid-template-columns:repeat(2,minmax(0,1fr)) }
 :where(.report-data) .incubator label { flex-basis:35% }
 :where(.report-data) .egg-row,:where(.report-data) .egg-head { padding-inline:8px; font-size:0.728rem }
}
@media(max-width:760px) {
 :where(.report-data) .incubator label { flex-basis:100% }
 :where(.report-data) .incubator button { flex-grow:1 }
 :where(.report-data) .egg-row { grid-template-columns:repeat(4,minmax(0,1fr)); text-align:left; gap:5px 10px }
 :where(.report-data) .egg-row strong { grid-column:1/-1 }
 :where(.report-data) .egg-row [data-head]::before { display:block; content:attr(data-head); color:var(--muted); font-size:0.656rem; font-weight:500 }
 :where(.report-data) .egg-head { display:none }
}
@media(max-width:595px) {
 :where(.report-data) .egg-grid { grid-template-columns:minmax(0,1fr) }
 :where(.report-data) .egg-row { grid-template-columns:repeat(2,minmax(0,1fr)) }
 :where(.report-data) .egg-tile { padding:12px }
 :where(.report-data) .incubator { gap:9px }
 :where(.report-data) .incubator label { font-size:0.736rem }
 :where(.report-data) .incubator select { font-size:0.744rem }
 :where(.report-data) .modes a { font-size:0.8rem; min-height:42px }
}

/* Only the respawn study uses the matched windows and time grid. */
:where(.report-data) .study,:where(.report-data) .study-numbers>div,:where(.report-data) .focus-breakdown>article { min-width:0; overflow-wrap:anywhere }
:where(.report-data) .wave-strip,:where(.report-data) .study-heading,:where(.report-data) .focus-title,:where(.report-data) .study-clock,:where(.report-data) .wave-strip>div {
  display:flex; align-items:center; flex-wrap:wrap; gap:12px 22px }
:where(.report-data) .wave-strip,:where(.report-data) .study-heading { justify-content:space-between }
:where(.report-data) .wave-strip { padding:15px 24px; border:1px solid light-dark(#c9deea,#414451); background:linear-gradient(105deg,light-dark(#f5fdff,#212229),light-dark(#f6faff,#212229) 57%,light-dark(#fffffff0,#212229));
  border-radius:18px; font-size:0.744rem }
:where(.report-data) .wave-strip>span { color:light-dark(#395d83,#9fc4fd) }
:where(.report-data) .wave-strip>div a,:where(.report-data) .study-jump a,:where(.report-data) .study-clock span { background:light-dark(white,#212229); padding:9px 14px; border-radius:12px; box-shadow:0 2px 7px #345b8b0d }
:where(.report-data) .study-heading>div:first-child { flex:1 1 360px }
:where(.report-data) .study .note { margin:12px 0 6px; color:light-dark(#4b6582,#9fc4fd) }
:where(.report-data) .study-heading .note { max-width:47em }
:where(.report-data) .study-clock { text-align:center; font-size:0.704rem; color:light-dark(#476585,#9fc4fd); gap:8px }
:where(.report-data) .study-clock span { background:light-dark(#eaf2fc,#292c38) }
:where(.report-data) .study-clock span:last-child { background:light-dark(#e2f6f2,#233d3a); color:light-dark(#13625f,#82ddc0) }
:where(.report-data) .study-clock i { font-style:normal }
:where(.report-data) .study-numbers,:where(.report-data) .focus-breakdown { display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); gap:13px; margin:18px 0 }
:where(.report-data) .study-numbers>div,:where(.report-data) .focus-breakdown article {
  border:1px solid light-dark(#dce9f4,#414451); border-radius:17px; background:linear-gradient(140deg,light-dark(#f5faff,#212229),light-dark(#fff,#212229)); padding:18px; color:light-dark(#355675,#9fc4fd) }
:where(.report-data) .study-numbers strong,:where(.report-data) .pair-entry strong { display:block; font-size:clamp(1.04rem,2.2vw,1.504rem); color:light-dark(#174b83,#9fc4fd); font-weight:700 }
:where(.report-data) .study small { display:block; overflow-wrap:anywhere; line-height:1.4; margin:3px 0 }
:where(.report-data) .study-more,:where(.report-data) .pair-entry { margin-top:14px; padding:13px 0 0; border-top:1px solid var(--line) }
:where(.report-data) .study-more summary { padding-block:6px }
:where(.report-data) .cohorts { width:100%; table-layout:fixed; margin-top:14px }
:where(.report-data) .cohorts td,:where(.report-data) .cohorts th { text-align:center; padding:12px 6px; font-size:0.72rem; overflow-wrap:anywhere; white-space:normal }
:where(.report-data) .cohorts small { font-size:0.64rem }
:where(.report-data) .cohorts tr:last-child,:where(.report-data) .cohorts td:last-child { background:light-dark(#f1f6fb,#212229) }
:where(.report-data) .pair-entry { display:grid; grid-template-columns:minmax(125px,1fr) minmax(140px,3fr) minmax(136px,1fr); gap:20px; align-items:center }
:where(.report-data) .pair-entry>div:last-child { text-align:right }
:where(.report-data) .pair-entry .track { height:13px }
:where(.report-data) .pair-entry small { margin:5px 0 }
:where(.report-data) .pair-entry .track>* { background:linear-gradient(94deg,#2679bb,#3aab9c) }
:where(.report-data) .focus-title { gap:15px; flex-wrap:nowrap; margin-top:14px }
:where(.report-data) .focus-title .note { margin-top:3px }
:where(.report-data) .focus-title :is(img,.guide-pet) { border-radius:16px; background-color:light-dark(#edf6ff,#212229) }
:where(.report-data) .focus-breakdown article>div { margin-top:12px; padding-top:6px; display:grid;
  grid-template-columns:minmax(0,1fr) auto; gap:2px 6px; align-items:center }
:where(.report-data) .focus-breakdown article>div>span:first-child { font-size:0.752rem }
:where(.report-data) .focus-breakdown article strong { font-size:0.904rem; color:light-dark(#185492,#9fc4fd) }
:where(.report-data) .focus-breakdown article>div:nth-of-type(2) strong { color:light-dark(#725581,#c2adfc) }
:where(.report-data) .focus-breakdown .track { display:block; height:9px; margin:5px 0 }
:where(.report-data) .focus-breakdown small,:where(.report-data) .focus-breakdown .track { grid-column:1/-1 }
:where(.report-data) .focus-breakdown article>div:nth-of-type(2) .track span { background:linear-gradient(90deg,#9678ba,#c791b8) }
:where(.report-data) .focus-breakdown article>p { border-top:1px solid var(--line); margin-top:12px; padding-top:12px; font-size:0.704rem }
:where(.report-data) .study .lookup { margin:15px 0; align-items:flex-end; display:flex; flex-wrap:wrap }
:where(.report-data) .study .lookup label { min-width:0; flex:0 1 320px }
:where(.report-data) .study .lookup select { width:100%; text-overflow:ellipsis; min-width:0 }
@media(max-width:1090px) {
  :where(.report-data) .study-numbers,:where(.report-data) .focus-breakdown { grid-template-columns:repeat(2,minmax(0,1fr)) }
}
@media(max-width:1010px) {
  :where(.report-data) .cohorts,:where(.report-data) .cohorts tbody,:where(.report-data) .cohorts td,:where(.report-data) .cohorts th { display:block; width:100% }
  :where(.report-data) .cohorts thead { display:none }
  :where(.report-data) .cohorts tr { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:5px; margin-top:12px }
  :where(.report-data) .cohorts tr th,:where(.report-data) .cohorts tr td:last-child { grid-column:1/-1 }
  :where(.report-data) .cohorts td::before { content:attr(data-head); display:block; color:light-dark(#4b6582,#9fc4fd); font-size:0.688rem; text-align:center }
  :where(.report-data) .cohorts th,:where(.report-data) .cohorts td { padding:7px; text-align:center }
  :where(.report-data) .cohorts tr th { color:light-dark(#224f80,#9fc4fd); background:light-dark(#e5f1fb,#292c38); border-radius:10px }
  :where(.report-data) .wave-strip { gap:12px }
  :where(.report-data) .wave-strip>div { order:3; flex-basis:100%; gap:5px 15px }
}
@media(max-width:650px) {
  :where(.report-data) .pair-entry { grid-template-columns:minmax(0,1fr) minmax(0,1fr); gap:9px }
  :where(.report-data) .pair-entry>div:nth-child(2) { order:3; grid-column:1/-1 }
  :where(.report-data) .wave-strip { padding:15px 12px }
  :where(.report-data) .wave-strip a { font-size:0.688rem; padding:8px 5px }
  :where(.report-data) .study-numbers { gap:8px }
  :where(.report-data) .study-numbers>div { font-size:0.704rem; padding:12px }
  :where(.report-data) .focus-breakdown { grid-template-columns:minmax(0,1fr) }
}
@media(max-width:465px) {
  :where(.report-data) .study-numbers { grid-template-columns:1fr }
  :where(.report-data) .study-numbers>div { display:flex; align-items:baseline; justify-content:space-between; gap:2px 8px; flex-wrap:wrap }
  :where(.report-data) .study-numbers small { flex-basis:100% }
}
/* Same-origin page swaps, tactile filters and charts. No client runtime,
   background polling or moving elements when reduced motion is requested. */
@view-transition { navigation:auto; }
@keyframes appear { from { opacity:.3; transform:translateY(7px) } }
@keyframes fill-line { from { transform:scaleX(0) } }
@keyframes fill-bar { from { transform:scaleY(0) } }
@media (prefers-reduced-motion:no-preference) {
  ::view-transition-new(root) { animation:appear .24s both }
  ::view-transition-old(root) { animation:fade .16s reverse both }
  @keyframes fade { from { opacity:0 } }
  :where(.report-data) .metric,:where(.report-data) .tile,:where(.report-data) .brief a,:where(.report-data) .filters a,:where(.report-data) button,:where(.report-data) .action,:where(.report-data) .wave-strip a { transition:transform .18s,background-color .2s,box-shadow .2s }
  :where(.report-data) .metric :is(img,.guide-pet),:where(.report-data) .avatar :is(img,.guide-pet),:where(.report-data) .focus-title :is(img,.guide-pet) { transition:transform .24s }
  :where(.report-data) .metric:active,:where(.report-data) a.action:active,:where(.report-data) .filters a:active,:where(.report-data) button:active { transform:scale(.975) }
  :where(.report-data) .track>* { transform-origin:left; animation:fill-line .4s cubic-bezier(.22,.8,.35,1) }
  :where(.report-data) .grades .track>div,:where(.report-data) .chart i { transform-origin:bottom; animation:fill-bar .4s cubic-bezier(.22,.8,.35,1) }
  :where(.report-data) details[open]>:not(summary) { animation:appear .2s }
  @media(hover:hover) {
    :where(.report-data) .metric:hover,:where(.report-data) .tile:hover,:where(.report-data) .brief a:hover { transform:translateY(-2px); box-shadow:0 9px 24px #25538016 }
    :where(.report-data) .metric:hover :is(img,.guide-pet),:where(.report-data) .tile:hover .avatar :is(img,.guide-pet) { transform:translateY(-2px) rotate(-3deg) }
  }
}
@media(prefers-reduced-motion:reduce) {
  ::view-transition-old(root),::view-transition-new(root),::view-transition-group(root) { animation:none }
}


/* Observatory. The sky, orbit and local transitions don't fetch any frames. */
:where(.report-data) .filters { position:relative; z-index:1; margin-top:-65px; padding:18px 22px; gap:14px 18px;
  border-color:light-dark(white,#414451); border-radius:23px; background:linear-gradient(125deg,light-dark(#fffffff5,#212229),light-dark(#f9fcffeF,#212229));
  backdrop-filter:blur(20px); box-shadow:0 13px 38px #1a448219,0 2px 6px #23447607 }
:where(.report-data) .modes { background:light-dark(#edf3fc,#292c38); padding:4px; border-radius:15px }
:where(.report-data) .modes a { display:flex; justify-content:center; align-items:center; gap:.55em; border-radius:12px; min-height:45px }
:where(.report-data) .modes a:before { content:"✧"; font-size:1.22em }
:where(.report-data) .modes a:last-child:before { content:""; width:.73em; height:.93em; border:2px solid currentColor; border-radius:50% 50% 52% 52% / 62% 62% 42% 42%; transform:rotate(20deg) }
)css"
R"css(:where(.report-data) .modes a[aria-current] { box-shadow:0 4px 14px #1664cb38; background:linear-gradient(116deg,#234fae,#267be4,#2d9bd9) }
:where(.report-data) .modes a:last-child[aria-current] { background:linear-gradient(116deg,#5243aa,#7f57c6,#ad6ec6) }
:where(.report-data) .realms,:where(.report-data) .period { background:light-dark(#eaf1fb,#292c38); padding:4px; border-radius:14px }
:where(.report-data) .realms a,:where(.report-data) .period a { display:flex; align-items:center; justify-content:center; padding:8px 14px; min-height:39px }
:where(.report-data) .realms a[aria-current] { background:light-dark(#fff,#212229); color:light-dark(#154da0,#9fc4fd); box-shadow:0 2px 7px #1b519c21 }
:where(.report-data) .realms a[aria-current]::before,:where(.report-data) .region::before { content:""; width:7px; height:7px; background:currentColor; border-radius:50%; margin-right:8px }
:where(.report-data) .region { min-height:32px; display:inline-flex; align-items:center; padding:5px 14px; border-radius:20px;
  font-size:0.72rem; background:light-dark(#d8e9ff,#293b56); color:light-dark(#174da1,#9fc4fd) }
:where(.report-data) .region.cn { background:light-dark(#ffdfdf,#292c38); color:light-dark(#96344c,#f4c285) }
:where(.report-data) .region.global { background:light-dark(#cbf4ec,#233d3a); color:light-dark(#095f56,#82ddc0) }
:where(.report-data) .scope { margin-top:9px; gap:8px 14px }
:where(.report-data) .metric,:where(.report-data) .panel,:where(.report-data) .tile { border-radius:21px }
:where(.report-data) .metric { overflow:hidden; padding:21px 20px; box-shadow:0 6px 20px #28578f0a;
  background:radial-gradient(circle at 92% 7%,var(--tint) 0 28%,transparent 65%),light-dark(#fffffff7,#212229) }
:where(.report-data) .metric h3 { max-width:76%; line-height:1.5 }
:where(.report-data) .metric img { width:27%; height:auto; right:3%; top:6%; filter:drop-shadow(0 7px 6px #1c375522) }
:where(.report-data) .metric p { letter-spacing:-.025em; font-size:clamp(1.2rem,2.43vw,2rem); margin-top:10px }
:where(.report-data) .metric::after { content:""; position:absolute; width:44px; height:4px; background:var(--hue);
  opacity:.6; bottom:0; left:21px; border-radius:6px 6px 0 0 }
:where(.report-data) .metric[aria-current] { box-shadow:0 6px 22px #4877dd17,inset 0 0 0 1px #8cb9fb }
:where(.report-data) .track { background:light-dark(#eaf0f9,#292c38) }
:where(.report-data) .panel-title h2 { letter-spacing:.015em }
@media(max-width:1140px) {
  :where(.report-data) .cal { order:2; width:100% }
  :where(.report-data) .source { order:3 }
  :where(.report-data) .period { margin-left:auto }
}
@media(max-width:800px) {
  :where(.report-data) .filters { padding:14px }
  :where(.report-data) .metric { padding:16px }
}
@media(max-width:660px) {
  :where(.report-data) .filters { padding:12px; margin-top:-51px; gap:10px; border-radius:20px }
  :where(.report-data) .realms,:where(.report-data) .period { width:100%; display:grid; grid-template-columns:repeat(3,minmax(0,1fr)) }
  :where(.report-data) .period { grid-template-columns:repeat(4,minmax(0,1fr)); order:2 }
  :where(.report-data) .period a,:where(.report-data) .realms a { padding:8px 2px; font-size:0.688rem }
  :where(.report-data) .cal { gap:8px; order:1 }
  :where(.report-data) .cal label { flex-flow:row nowrap; min-width:0; max-width:100% }
  :where(.report-data) .cal input[type=date] { width:auto; flex-grow:1 }
  :where(.report-data) .cal button { padding:8px 14px }
  :where(.report-data) .cal .text-link { padding-inline:0 }
  :where(.report-data) .scope { margin-top:4px; gap:8px }
  :where(.report-data) .metric { padding:13px }
  :where(.report-data) .metric:nth-child(n) h3 { max-width:76% }
  :where(.report-data) .metric img { width:26%; top:8px }
  :where(.report-data) .metric p { font-size:1.096rem }
}
@media(max-width:370px) {
  :where(.report-data) .cal label { flex-basis:100% }
  :where(.report-data) .metric h3 { font-size:0.648rem }
  :where(.report-data) .metric { padding:10px }
  :where(.report-data) .metric p { font-size:0.984rem }
  :where(.report-data) .realms a,:where(.report-data) .period a { font-size:0.64rem }
}

@property --arc { syntax:"<angle>"; inherits:false; initial-value:360deg }
@keyframes orbit { from { transform:rotate(10deg) } to { transform:rotate(370deg) } }
@keyframes meteor {
  0%,65% { opacity:0; transform:translate3d(60px,-40px,0) rotate(-36deg) }
  70% { opacity:1 }
  85%,100% { opacity:0; transform:translate3d(-395px,291px,0) rotate(-36deg) }
}
@keyframes arrival { from { opacity:0; transform:translate3d(0,23px,0) scale(.975) } }
@keyframes wander { 0%,100% { transform:translateY(1px) rotate(0) } 48% { transform:translateY(-7px) rotate(-4deg) } }
@keyframes pop { 0% { transform:scale(.7); opacity:.1 } 68% { transform:scale(1.055) } }
@keyframes ring-in { from { --arc:0deg } to { --arc:360deg } }
@keyframes expand { from { transform:scaleX(0) } }
@keyframes shine { 0%,42% { background-position:115% center } 70%,100% { background-position:-75% center } }
@keyframes fade-up { from { opacity:.38; transform:translateY(19px) } }
@keyframes page-out { to { opacity:0; transform:translateY(-12px) scale(.992) } }
@media(prefers-reduced-motion:no-preference) {
  ::view-transition-old(root) { animation:page-out .25s ease-in both }
  ::view-transition-new(root) { animation:arrival .48s var(--ease) .07s both }
  :where(.report-data) .filters,:where(.report-data) .scope,:where(.report-data) .metric,:where(.report-data) .brief { animation:arrival .71s var(--ease) backwards }
  :where(.report-data) .region,:where(.report-data) .realms a[aria-current],:where(.report-data) .period a[aria-current] { animation:pop .52s var(--ease) both }
  :where(.report-data) .realms a[aria-current]::before,:where(.report-data) .region::before { animation:pop 1.9s ease-out infinite }
  :where(.report-data) .metric:nth-child(2) { animation-delay:.1s }
  :where(.report-data) .metric:nth-child(3) { animation-delay:.18s }
  :where(.report-data) .metric:nth-child(4) { animation-delay:.26s }
  :where(.report-data) .metric img { animation:wander 3.35s ease-in-out infinite }
  :where(.report-data) .metric:nth-child(2) img { animation-delay:-1.2s }
  :where(.report-data) .metric:nth-child(3) img { animation-delay:-2.1s }
  :where(.report-data) .metric:nth-child(4) img { animation-delay:-.65s }
  :where(.report-data) .metric:hover img,:where(.report-data) .tile:hover img { scale:1.13 }
  :where(.report-data) .metric img,:where(.report-data) .tile img { transition:scale .32s var(--ease) }
  :where(.report-data) .metric::after { animation:expand .78s var(--ease) .15s backwards; transform-origin:left }
  :where(.report-data) .metric:hover,:where(.report-data) .tile:hover { transform:translateY(-5px); box-shadow:0 16px 32px #2949991a }
  :where(.report-data) .modes a[aria-current] { position:relative; overflow:hidden }
  :where(.report-data) .modes a[aria-current]::after { content:""; position:absolute; inset:0; pointer-events:none;
    background:linear-gradient(110deg,transparent 44%,#fff3 50%,transparent 56%) 115% center/250% 100%;
    animation:shine 5s ease-in-out infinite }
  :where(.report-data) .modes a,:where(.report-data) .segment a,:where(.report-data) .filters button { transition:all .28s var(--ease) }
  :where(.report-data) .ring { animation:ring-in 1.2s var(--ease) backwards; mask-image:conic-gradient(black var(--arc),transparent 0) }
  :where(.report-data) .track>*,:where(.report-data) .grades .track>div,:where(.report-data) .chart i { animation-duration:.95s }
  :where(.report-data) .chart a:hover i { filter:saturate(1.4); translate:0 -3px }
  :where(.report-data) .chart i { transition:translate .2s,filter .2s }
  :where(.report-data) details[open]>:not(summary) { animation:arrival .42s var(--ease) }
  @supports (animation-timeline:view()) {
    :where(.report-data) .panel,:where(.report-data) .brief,:where(.report-data) .tile,:where(.report-data) .wave-strip { animation:fade-up linear backwards; animation-timeline:view(block);
      animation-range:entry 0% entry 16% }
    :where(.report-data) .track>*,:where(.report-data) .grades .track>div,:where(.report-data) .chart i,:where(.report-data) .ring { animation-timeline:view(block); animation-range:entry 0% cover 27%;
      animation-fill-mode:backwards }
  }
}

:where(.report-data) .clock-study .note { margin-top:12px }
:where(.report-data) .hour-picks,:where(.report-data) .hour-key,:where(.report-data) .hour-mix { display:flex; flex-wrap:wrap; align-items:center; gap:4px 14px }
:where(.report-data) .hour-picks { margin-top:12px }
:where(.report-data) .hour-key { justify-content:space-between; padding:0 2px 14px }
:where(.report-data) .hour-key span { color:var(--muted); margin-right:auto; font-size:.91em }
:where(.report-data) .hour-key b { font-size:.92em; color:light-dark(#155da2,#9fc4fd) }
:where(.report-data) .hour-plot { margin:16px 0; padding:16px; border-radius:19px; background:linear-gradient(125deg,light-dark(#f5faff,#212229),light-dark(#eef6ff,#212229) 65%,light-dark(#f8f3ff,#212229)); border:1px solid light-dark(#d3e5f9,#414451) }
:where(.report-data) .hour-chart { display:grid; grid-template-columns:repeat(24,minmax(0,1fr)); gap:10px clamp(3px,.6vw,10px); text-align:center }
:where(.report-data) .hour-chart i { display:flex; align-items:end; width:100%; height:clamp(72px,9vw,136px); overflow:hidden; border-radius:9px 9px 4px 4px; background:#dce8f570 }
:where(.report-data) .hour-chart b { width:100%; min-height:3px; background:linear-gradient(light-dark(#42c7c5,#233d3a),#387ad4); border-radius:9px 9px 4px 4px; transform-origin:bottom }
:where(.report-data) .hour-chart .top-hour { background:linear-gradient(light-dark(#ffce6c,#45362c),#fa8562) }
:where(.report-data) .hour-chart span:hover b { filter:saturate(1.6) }
:where(.report-data) .hour-chart small { display:block; color:var(--muted); margin:5px 0; font-size:0.672rem }
:where(.report-data) .hour-table { padding:0; margin:10px 0; list-style:none }
:where(.report-data) .hour-table li { display:grid; grid-template-columns:4em minmax(120px,.55fr) minmax(0,1fr); gap:4px 16px; align-items:baseline; border-top:1px solid var(--line); padding:9px 0; overflow-wrap:anywhere }
:where(.report-data) .hour-mix span::before { content:""; display:inline-block; margin-right:6px; width:.6em; height:.6em; border-radius:50%; background:var(--dot) }
:where(.report-data) .hour-rates li b,:where(.report-data) .hour-plot summary,:where(.report-data) .world-time>summary,:where(.report-data) .hour-rates summary { color:var(--link) }
:where(.report-data) .world-time,:where(.report-data) .hour-rates { margin-top:8px; padding:0 12px; border:1px solid var(--line); border-radius:16px }
:where(.report-data) .world-time>summary,:where(.report-data) .hour-rates summary,:where(.report-data) .hour-plot summary { padding:10px 0; cursor:pointer; font-weight:600 }
:where(.report-data) .world-time>summary span { float:right; color:var(--muted); font-size:0.76rem }
:where(.report-data) .world-time .hour-rates { margin-bottom:12px }
@keyframes hour-rise { from { transform:scaleY(.04); opacity:.2 } }
@media (prefers-reduced-motion:no-preference) {
  :where(.report-data) .hour-chart b { animation:hour-rise .8s cubic-bezier(.17,.67,.19,1) backwards }
  @supports (animation-timeline:view()) {
    :where(.report-data) .hour-chart b { animation-timeline:view(block); animation-range:entry 0% cover 27% }
  }
}
@media(max-width:750px) {
  :where(.report-data) .hour-plot { padding:12px 9px }
  :where(.report-data) .hour-chart { grid-template-columns:repeat(12,minmax(0,1fr)) }
  :where(.report-data) .hour-chart small { font-size:0.616rem }
  :where(.report-data) .hour-table li { grid-template-columns:minmax(0,auto) minmax(0,1fr); gap:4px 10px }
  :where(.report-data) .hour-mix,:where(.report-data) .hour-table li b { grid-column:1/-1 }
  :where(.report-data) .hour-rates li b::after { content:" / 100 h" }
}

:where(.report-data) .hour-picks a[aria-current] { background:#1d61bd; color:white }
:where(.report-data) .outcome-study h3 { display:flex; gap:6px 18px; flex-wrap:wrap; align-items:baseline; margin:22px 0 10px; font-size:0.824rem }
:where(.report-data) .outcome-study small { color:var(--muted); font-weight:500 }
:where(.report-data) .outcome-row { display:grid; grid-template-columns:minmax(0,1.6fr) minmax(0,1.1fr) minmax(0,1fr) minmax(0,1fr) minmax(0,1.45fr); align-items:center; gap:5px 12px; padding:8px 12px; border-top:1px solid var(--line); overflow-wrap:anywhere }
:where(.report-data) .outcome-row:nth-of-type(even) { background:light-dark(#f4f9ff,#212229) }
:where(.report-data) .outcome-row>a { font-weight:650 }
:where(.report-data) .outcome-row a[aria-current] { text-decoration:underline; text-underline-offset:5px }
:where(.report-data) .outcome-row>div { display:flex; flex-wrap:wrap; gap:0 12px; justify-content:flex-end }
:where(.report-data) .outcome-row a { display:inline-flex; align-items:center; min-height:36px }
:where(.report-data) .outcome-row b { color:light-dark(#136b76,#9fc4fd) }
@media(max-width:980px) {
  :where(.report-data) .outcome-row { grid-template-columns:repeat(2,minmax(0,1fr)); font-size:0.736rem; padding:10px 5px }
  :where(.report-data) .outcome-row>div { grid-column:1/-1; justify-content:flex-start; gap:0 24px }
  :where(.report-data) .outcome-row a { min-height:40px }
}

)css"
R"css(:where(.report-data) .modes { grid-template-columns:repeat(3,minmax(0,1fr)) }
:where(.report-data) .modes a span { text-align:center; line-height:1.25 }
:where(.report-data) .modes a small { display:block; color:inherit; font-size:0.576rem; font-weight:600; margin-top:2px }
:where(.report-data) .kibo-modes { padding:3px; background:light-dark(#edf3fc,#292c38); border-radius:12px }
:where(.report-data) .kibo-modes a { color:light-dark(#38577b,#9fc4fd); text-align:center }
:where(.report-data) .kibo-modes a[aria-current] { background:light-dark(#fff,#212229); color:light-dark(#17489b,#9fc4fd); box-shadow:0 1px 5px #36558229 }
:where(.report-data) .frequency-guide { margin:12px 0 22px; color:light-dark(#355577,#9fc4fd); font-variant-numeric:tabular-nums }
:where(.report-data) .frequency-guide>div { display:grid; grid-template-columns:repeat(auto-fit,minmax(min(100%,300px),1fr)); gap:10px }
:where(.report-data) .frequency-guide>div>div { display:flex; flex-wrap:wrap; align-items:baseline; gap:5px 12px; padding:12px 15px;
  border-radius:16px; background:linear-gradient(120deg,light-dark(#edf6ff,#212229),light-dark(#f1f1fc,#292c38)); border:1px solid light-dark(#d6e5f7,#414451) }
:where(.report-data) .frequency-guide strong { color:light-dark(#1c4067,#9fc4fd); flex:auto }
:where(.report-data) .frequency-guide b { color:light-dark(#1456a7,#9fc4fd) }
:where(.report-data) .frequency-guide small { width:100%; font-size:0.688rem }
:where(.report-data) .frequency-guide details { margin-top:8px; font-size:0.704rem }
:where(.report-data) .frequency-guide summary { cursor:pointer; color:light-dark(#275d92,#9fc4fd); padding:4px 0 }
:where(.report-data) .frequency-guide p { margin-top:5px }
:where(.report-data) .memory-study .banner-grid { grid-template-columns:repeat(auto-fit,minmax(min(100%,268px),1fr)) }
:where(.report-data) .memory-study ul { padding:0; margin:8px 0; list-style:none }
:where(.report-data) .memory-study li { display:grid; grid-template-columns:2em minmax(0,1fr) minmax(3em,auto) 4.3em; gap:6px; align-items:center; padding:4px 0 }
:where(.report-data) .memory-study li b,:where(.report-data) .memory-study li small { text-align:right }
:where(.report-data) .memory-study .track { margin:0 }
@media(max-width:780px) { :where(.report-data) .modes { grid-template-columns:1fr 1fr 1.4fr } }
:where(.report-data) .modes a:last-child:before { content:"◇"; width:auto; height:auto; border:0; transform:none }
:where(.report-data) .modes a:nth-child(2):before { content:"☆" }
:where(.report-data) .modes a:nth-child(2)[aria-current] { background:linear-gradient(115deg,#954987,#b45c67,#be6b37) }
:where(.report-data) .modes a:last-child[aria-current] { background:linear-gradient(115deg,#135a86,#1c7779,#268a76) }
:where(.report-data) .banners .hour-picks { gap:4px }
:where(.report-data) .draw-dates { margin:16px 0; border-block:1px solid var(--line); padding:14px 0 }
:where(.report-data) .banner-grid,:where(.report-data) .draw-atlas { display:grid; grid-template-columns:repeat(auto-fit,minmax(min(100%,234px),1fr)); gap:12px; margin:14px 0 }
:where(.report-data) .banner-grid article,:where(.report-data) .draw-metrics>div { padding:16px; background:linear-gradient(132deg,light-dark(#f3f8ff,#212229),light-dark(#f8f6ff,#212229));
    display:flex; flex-direction:column; border:1px solid light-dark(#d9e6f5,#414451); gap:4px; border-radius:17px }
:where(.report-data) .banner-grid article.chosen,:where(.report-data) .draw-atlas a[aria-current] { border-color:#336fc0; background:light-dark(#eef6ff,#212229); box-shadow:0 0 0 2px #5198ec40 }
:where(.report-data) .banner-grid article a:first-child { display:flex; flex-direction:column; gap:4px; color:var(--ink) }
:where(.report-data) .banner-grid article span { font-size:0.728rem }
:where(.report-data) .banner-grid article strong { color:var(--link); font-size:0.92rem; margin:1px 0 5px }
:where(.report-data) .banner-grid article small,:where(.report-data) .draw-items small,:where(.report-data) .draw-results small { color:var(--muted) }
:where(.report-data) .banner-grid .text-link { padding:8px 0 }
:where(.report-data) .draw-metrics,:where(.report-data) .draw-lists { display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); gap:16px; margin:18px 0 }
:where(.report-data) .draw-metrics>div { background:linear-gradient(124deg,light-dark(#f0f7ff,#212229),light-dark(#f2f6fd,#212229)); border:none; font-size:0.744rem }
:where(.report-data) .draw-metrics>div:nth-child(3) { background:linear-gradient(124deg,light-dark(#fff5e0,#292c38),light-dark(#fff4f0,#212229)) }
:where(.report-data) .draw-metrics>div:nth-child(4) { background:linear-gradient(124deg,light-dark(#f5f0ff,#292c38),light-dark(#f6f2fd,#292c38)) }
:where(.report-data) .draw-metrics strong { font-size:clamp(1.016rem,2.2vw,1.6rem); line-height:1.4 }
:where(.report-data) .draw-lists { grid-template-columns:repeat(2,minmax(0,1fr)); gap:18px 32px }
:where(.report-data) .draw-lists h3,:where(.report-data) .draw-items h3 { font-size:0.864rem }
:where(.report-data) .draw-lists ul,:where(.report-data) .draw-history { list-style:none; padding:0; margin:10px 0 0 }
:where(.report-data) .draw-lists li { display:grid; grid-template-columns:7em minmax(0,1fr) minmax(2em,.4fr) minmax(4em,.5fr);
    gap:10px; align-items:center; padding:7px 0; font-size:0.736rem }
:where(.report-data) .draw-lists .track { height:9px; margin:0 }
:where(.report-data) .draw-lists b,:where(.report-data) .draw-lists small { text-align:right; font-size:0.712rem }
:where(.report-data) .draw-items summary,:where(.report-data) .draw-clock summary,:where(.report-data) .draw-results summary { cursor:pointer; padding:12px 0; font-weight:600; color:var(--link) }
:where(.report-data) .draw-items details,:where(.report-data) .draw-results details { border-top:1px solid var(--line) }
:where(.report-data) .draw-items h3 { display:flex; gap:3px 14px; flex-wrap:wrap; align-items:baseline; margin:20px 0 10px }
:where(.report-data) .draw-atlas { margin:4px 0 14px; gap:8px }
:where(.report-data) .draw-atlas a { display:flex; align-items:center; align-self:stretch; min-width:0; padding:10px; gap:8px; background:light-dark(#f6faff,#212229); border:1px solid light-dark(#e0eaf7,#414451); border-radius:14px }
:where(.report-data) .draw-atlas a:hover,:where(.report-data) .banner-grid article:hover { border-color:light-dark(#6f9bcc,#414451) }
:where(.report-data) .draw-thumb { display:grid; place-items:center; border-radius:50%; color:light-dark(#3970ba,#9fc4fd); background:light-dark(#dfedff,#293b56) center/cover no-repeat; flex:0 0 42px; height:42px; font-size:1rem }
:where(.report-data) .draw-thumb[style] { color:transparent }
:where(.report-data) .draw-atlas a strong,:where(.report-data) .draw-atlas a b,:where(.report-data) .draw-atlas a small { display:block; font-size:0.744rem }
:where(.report-data) .draw-atlas a small { font-size:0.648rem }
:where(.report-data) .draw-atlas a b { margin-left:auto; font-size:0.704rem; color:light-dark(#166d77,#9fc4fd) }
:where(.report-data) .draw-scroll { max-height:440px; overflow:auto }
:where(.report-data) .draw-history li { display:grid; align-items:center; grid-template-columns:1fr 1.5fr 1.65fr .7fr; gap:6px 14px; padding:10px; font-size:0.744rem; border-top:1px solid var(--line) }
:where(.report-data) .draw-history li:nth-child(odd) { background:light-dark(#f0f6ff,#212229) }
:where(.report-data) .draw-history li span:last-child { text-align:right }
@media(max-width:920px) {
  :where(.report-data) .draw-metrics,:where(.report-data) .draw-lists { grid-template-columns:repeat(2,minmax(0,1fr)); gap:10px }
  :where(.report-data) .draw-lists { grid-template-columns:1fr }
  :where(.report-data) .draw-history li { grid-template-columns:1fr 1fr }
}
@media(max-width:580px) {
  :where(.report-data) .kibo-modes { width:100% }
  :where(.report-data) .kibo-modes a { flex:auto }
  :where(.report-data) .modes a { font-size:0.704rem; padding:6px 3px }
  :where(.report-data) .modes a::before { display:none }
  :where(.report-data) .draw-metrics>div { padding:10px; font-size:0.68rem }
  :where(.report-data) .draw-history li { grid-template-columns:1fr auto; padding:10px 3px; font-size:0.696rem }
  :where(.report-data) .draw-history li span:nth-child(2),:where(.report-data) .draw-history li span:nth-child(3) { grid-column:1/-1 }
  :where(.report-data) .draw-history li span:last-child { grid-column:2; grid-row:1 }
  :where(.report-data) .draw-lists li { grid-template-columns:auto minmax(2em,1fr) minmax(3em,auto) 4em; gap:5px; font-size:0.656rem }
  :where(.report-data) .draw-lists b,:where(.report-data) .draw-lists small { font-size:0.64rem }
  :where(.report-data) .draw-dates { flex-direction:column; align-items:stretch }
  :where(.report-data) .draw-dates label { display:flex; justify-content:space-between }
  :where(.report-data) .draw-dates button { width:100% }
  :where(.report-data) .banners .hour-picks a { padding:9px 11px }
}

@media print {
  :where(.report-data) .filters,:where(.report-data) .lookup,:where(.report-data) .tile-actions,:where(.report-data) .pager,:where(.report-data) .grade-link { display:none }
  :where(.report-data) .panel,:where(.report-data) .metric,:where(.report-data) .tile { box-shadow:none; break-inside:avoid }
  :where(.report-data) .trait-content { display:block; break-inside:avoid }
}

/* Section navigation and the journal front page */
:where(.report-data) .filters { margin-top:0; border-radius:20px; box-shadow:var(--card); backdrop-filter:none }
:where(.report-data) .front-filters { position:relative; display:flex; align-items:center; flex-wrap:wrap; z-index:2;
  gap:7px 14px; background:light-dark(#fffffff7,#212229); box-shadow:0 8px 24px #133c7a14; border:1px solid light-dark(#fff,#414451); border-radius:19px }
:where(.report-data) .front-filters { justify-content:space-between; margin-top:-56px; padding:14px 20px }
:where(.report-data) .front-filters .period { margin-left:0; align-self:auto }
:where(.report-data) .front-filters .realms,:where(.report-data) .front-filters .period { display:grid; width:auto; grid-template-columns:repeat(3,minmax(0,1fr)) }
:where(.report-data) .front-filters .segment a { padding-inline:18px; white-space:nowrap }
:where(.report-data) .front-filters h2 { display:flex; gap:12px; align-items:center; font-size:0.816rem; margin:0 }
:where(.report-data) .front-filters h2 time { font-weight:650; color:light-dark(#425b7d,#9fc4fd); font-variant-numeric:tabular-nums }
:where(.report-data) .front-filters p,:where(.report-data) .foreign { color:light-dark(#536984,#9fc4fd); font-size:0.72rem; line-height:1.6 }
:where(.report-data) .threshold { margin:-4px 4px 0; color:light-dark(#50637e,#9fc4fd); font-size:0.704rem; line-height:1.6 }
:where(.report-data) .journal { display:grid; grid-template-columns:minmax(0,1fr) minmax(275px,27%); gap:20px; align-items:start }
:where(.report-data) .feed { display:grid; gap:20px; min-width:0; grid-template-columns:minmax(0,1fr) }
:where(.report-data) .lead-story,:where(.report-data) .archive,:where(.report-data) .editor-note,:where(.report-data) .resources,:where(.report-data) .bulletin,:where(.report-data) .related { background:light-dark(#fffffff7,#212229); border-radius:22px;
  padding:clamp(17px,2.2vw,32px); box-shadow:var(--card); min-width:0; border:1px solid light-dark(#ffffffdf,#414451); overflow-wrap:anywhere }
:where(.report-data) :is(.journal,.resources,.bulletin,.editor-note,.related) h2 { font-size:clamp(0.904rem,1.45vw,1.136rem);
  line-height:1.5; letter-spacing:.015em; font-weight:720; color:light-dark(#243d62,#9fc4fd); margin:0 }
:where(.report-data) :is(.journal,.editor-note) p { color:light-dark(#4b607d,#9fc4fd); line-height:1.85; margin:9px 0 0; font-size:0.776rem }
:where(.report-data) .lead-story { display:grid; grid-template-columns:1fr 180px; align-items:center; gap:24px;
  background:radial-gradient(ellipse at 84% 5%,#d7eeff94,transparent 67%),light-dark(#fff,#212229) }
:where(.report-data) .overline { display:block; color:light-dark(#326fc0,#9fc4fd); font-weight:660; font-size:0.656rem; margin-bottom:10px; letter-spacing:.1em }
:where(.report-data) .overline::before { content:"✦"; color:light-dark(#cd8022,#f4c285); margin-right:7px }
:where(.report-data) .lead-aside { display:grid; gap:8px; grid-template-columns:minmax(0,1fr) }
:where(.report-data) .lead-aside a { background:light-dark(#edf5ff,#292c38); border-radius:16px; padding:12px 16px; display:flex;
  flex-wrap:wrap; align-items:center; justify-content:space-between; gap:8px; font-size:0.72rem; color:light-dark(#245697,#9fc4fd) }
:where(.report-data) .lead-aside a:nth-child(2) { background:light-dark(#e3f7f1,#233d3a); color:light-dark(#14645e,#82ddc0) }
:where(.report-data) .lead-aside a:nth-child(3) { background:light-dark(#f1edff,#292c38); color:light-dark(#564792,#c2adfc) }
:where(.report-data) .lead-aside b { font-size:0.976rem; line-height:1.2 }
:where(.report-data) .lead-story .lead-type { font-size:1.2rem; line-height:1.33; font-weight:720; color:light-dark(#174f9e,#9fc4fd) }
:where(.report-data) .read-more { display:inline-flex; align-items:center; padding:7px 16px; margin-top:16px; min-height:38px;
  background:light-dark(#e9f3ff,#292c38); color:light-dark(#1759b1,#9fc4fd); font-weight:650; border-radius:12px }
)css"
R"css(:where(.report-data) .kind-strip { border-radius:10px; display:flex; height:14px; margin:16px 0 8px; overflow:hidden }
:where(.report-data) .kind-strip i { background:var(--color) }
:where(.report-data) .key-list { padding:0; margin:0; list-style:none; display:flex; gap:3px 12px; flex-wrap:wrap; font-size:0.696rem }
:where(.report-data) .key-list li::before { content:""; display:inline-block; width:.68em; height:.68em; border-radius:50%;
  background:var(--color); margin-right:5px }
:where(.report-data) .resources div { margin-top:15px; display:flex; flex-wrap:wrap; gap:9px }
:where(.report-data) .resources a { font-weight:600; font-size:0.752rem; color:light-dark(#265594,#9fc4fd); background:light-dark(#edf4fc,#292c38);
  display:inline-flex; align-items:center; padding:7px 12px; border-radius:10px; min-height:39px }
:where(.report-data) .resources a:nth-child(3n) { color:light-dark(#117466,#82ddc0); background:light-dark(#e2f6ef,#233d3a) }
:where(.report-data) .archive .calendar { margin-top:17px; overflow:auto; max-height:25.6rem; border-radius:13px; scrollbar-width:thin }
:where(.report-data) .calendar table { width:100%; min-width:0; font-size:0.768rem; border-spacing:0; border-collapse:separate }
:where(.report-data) .calendar th,:where(.report-data) .calendar td { text-align:right; padding:6px 8px; height:auto; white-space:nowrap; border:0;
  border-bottom:1px solid light-dark(#e6eef8,#414451); font-weight:570 }
:where(.report-data) .calendar th:first-child { text-align:left }
:where(.report-data) .calendar thead th { background:light-dark(#eef5ff,#292c38); padding-block:12px; color:light-dark(#385f93,#9fc4fd); position:sticky; top:0; z-index:1; font-weight:670 }
:where(.report-data) .calendar tbody td { color:light-dark(#71849b,#9fc4fd) }
:where(.report-data) .calendar tbody tr:hover { background:light-dark(#f6f9ff,#212229) }
:where(.report-data) .calendar a { display:block; min-width:48px; font-weight:680; padding:8px; border-radius:8px; color:light-dark(#215aab,#9fc4fd);
  background:linear-gradient(to left,light-dark(#dbeeff,#293b56) var(--amount),transparent var(--amount)) }
:where(.report-data) .calendar a:hover { background:#245db5; color:white; text-decoration:none }
:where(.report-data) .editor-note details { color:light-dark(#285985,#9fc4fd); margin-top:10px }
:where(.report-data) .related>div { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:14px; margin-top:14px }
:where(.report-data) .related a { display:grid; gap:6px; color:light-dark(#1c539b,#9fc4fd); background:light-dark(#f0f6fc,#212229); border-radius:15px; padding:16px }
:where(.report-data) .related a span { font-size:0.728rem; color:light-dark(#50637d,#9fc4fd) }

/* Browser-native carousel. The radios remain in the focus and arrow-key order. */
:where(.report-data) .bulletin { display:grid; gap:16px 26px; grid-template-columns:minmax(0,1fr) minmax(0,1.04fr); align-items:start }
:where(.report-data) .bulletin { grid-template-columns:minmax(0,.88fr) minmax(0,1.12fr) }
:where(.report-data) .bulletin.plain { grid-template-columns:minmax(0,1fr) }
:where(.report-data) .press-heading { grid-column:1/-1; display:flex; flex-wrap:wrap; align-items:center; gap:7px 18px }
:where(.report-data) .press-heading h2::before { content:""; display:inline-block; width:5px; height:.95em; margin-right:9px; vertical-align:-.08em;
  border-radius:3px; background:linear-gradient(#2d77de,#2cbed1) }
:where(.report-data) .press-heading span { font-size:0.72rem; color:light-dark(#526985,#9fc4fd) }
:where(.report-data) .press-heading a { margin-left:auto; color:light-dark(#1f5aa2,#9fc4fd); font-size:0.76rem; font-weight:650; padding-block:5px }
:where(.report-data) .spotlight { display:flex; align-items:center; gap:6px; flex-wrap:wrap; position:relative; justify-content:center }
:where(.report-data) .spotlight input,:where(.report-data) .press-tabs input { width:1px; height:1px; position:absolute; overflow:hidden; clip-path:inset(50%);
  white-space:nowrap; opacity:0; margin:0 }
:where(.report-data) .spotlight label,:where(.report-data) .press-tabs label { padding:6px 12px; display:inline-flex; align-items:center; justify-content:center;
  min-height:36px; min-width:36px; font-weight:670; font-size:0.696rem; color:light-dark(#2e568c,#9fc4fd); border-radius:12px; background:light-dark(#eff5fc,#292c38) }
:where(.report-data) .spotlight input:checked+label,:where(.report-data) .press-tabs input:checked+label { color:white; background:#225eb3 }
:where(.report-data) .spotlight input:focus-visible+label,:where(.report-data) .press-tabs input:focus-visible+label { outline:3px solid #1458c0; outline-offset:2px }
:where(.report-data) .spotlight label:hover,:where(.report-data) .press-tabs label:hover { color:light-dark(#124380,#9fc4fd); background:light-dark(#d7eaff,#293b56) }
:where(.report-data) .spotlight .hold+label span:last-child,:where(.report-data) .spotlight .hold:checked+label span:first-child { display:none }
:where(.report-data) .spotlight .hold:checked+label span:last-child { display:inline }
:where(.report-data) .spotlight:has(.pick:checked) .hold,:where(.report-data) .spotlight:has(.pick:checked) .hold+label { display:none }
:where(.report-data) .slides { order:-1; position:relative; isolation:isolate; width:100%; aspect-ratio:16/9; min-height:186px;
  overflow:hidden; border-radius:17px; background:linear-gradient(120deg,#274579,#5296d9); margin-bottom:4px }
:where(.report-data) .slides::before { content:"✧"; position:absolute; inset:0; display:grid; place-items:center; font-size:3.6rem; color:#fff8 }
:where(.report-data) .slides a { position:absolute; display:flex; inset:0; align-items:end; visibility:hidden; opacity:0; color:white; background:transparent }
:where(.report-data) .slides img { position:absolute; top:0; left:0; width:100%; height:100%; object-fit:cover; color:transparent }
:where(.report-data) .slides span { display:block; position:relative; width:100%; padding:50px 18px 14px; line-height:1.5;
  background:linear-gradient(#071e4400,#071e44aa 55%,#071e44db); color:white; text-shadow:0 1px 4px #10233c;
  font-size:clamp(0.76rem,1.24vw,0.888rem); font-weight:670; overflow-wrap:anywhere }
:where(.report-data) .slides a:focus-visible { outline:3px solid #ffcb64; outline-offset:-4px }
:where(.report-data) .slides a:hover { color:#fff; text-decoration:none }
:where(.report-data) .spotlight input[id$="-1"]:checked~.slides .s1,:where(.report-data) .spotlight input[id$="-2"]:checked~.slides .s2,:where(.report-data) .spotlight input[id$="-3"]:checked~.slides .s3,:where(.report-data) .spotlight .roll:checked~.slides .s1 { opacity:1; visibility:visible }
:where(.report-data) .press-tabs { display:flex; flex-wrap:wrap; gap:6px; margin-bottom:12px }
:where(.report-data) .press-tabs label { padding:6px 10px }
:where(.report-data) .press-list:has(input[value="0"]:checked) .headline:not(.kind0),
:where(.report-data) .press-list:has(input[value="1"]:checked) .headline:not(.kind1),
:where(.report-data) .press-list:has(input[value="2"]:checked) .headline:not(.kind2),
:where(.report-data) .press-list:has(input[value="3"]:checked) .headline:not(.kind3),
:where(.report-data) .press-list:has(input[value="4"]:checked) .headline:not(.kind4) { display:none }
:where(.report-data) .headline { display:grid; grid-template-columns:auto minmax(0,1fr) auto; align-items:center; gap:11px;
  min-height:61px; padding-block:12px; line-height:1.5; border-bottom:1px solid light-dark(#e0e9f4,#414451) }
:where(.report-data) .headline:last-child { border:0 }
:where(.report-data) .headline b { font-weight:610; font-size:0.776rem; overflow-wrap:anywhere }
:where(.report-data) .headline>span { color:light-dark(#245da8,#9fc4fd); background:light-dark(#e9f2ff,#292c38); font-size:0.64rem; border-radius:8px; padding:4px 8px;
  text-align:center; line-height:1.55; font-weight:680; max-width:10em }
:where(.report-data) .headline time { font-size:0.664rem; color:light-dark(#566882,#9fc4fd); white-space:nowrap }
:where(.report-data) .headline.kind2 span { background:light-dark(#e2f7ee,#233d3a); color:light-dark(#126554,#82ddc0) }
:where(.report-data) .headline.kind3 span { background:light-dark(#fff0df,#292c38); color:light-dark(#924711,#f4c285) }
:where(.report-data) .headline.kind4 span { background:light-dark(#f1eaff,#292c38); color:light-dark(#6546a3,#c2adfc) }
:where(.report-data) .headline:hover { text-decoration:none }
:where(.report-data) .headline:hover b { color:light-dark(#1259a7,#9fc4fd); text-decoration:underline; text-underline-offset:5px }
@media(min-width:1001px) {
  :where(.report-data) .spotlight { position:sticky; top:20px }
}
@media(max-width:1100px) {
  :where(.report-data) .front-filters .segment a { padding-inline:10px }
  :where(.report-data) .lead-story { grid-template-columns:minmax(0,1fr); gap:16px }
  :where(.report-data) .lead-aside { grid-template-columns:repeat(3,minmax(0,1fr)) }
  :where(.report-data) .lead-aside a { padding:10px }
  :where(.report-data) .bulletin { gap:14px 17px }
  :where(.report-data) .headline { gap:8px; padding-block:9px; min-height:54px }
}
@media(max-width:910px) {
  :where(.report-data) .front-filters { padding:11px 14px }
  :where(.report-data) .front-filters h2 { width:100%; order:4; justify-content:center; margin:2px 0 0; font-size:0.768rem }
  :where(.report-data) .bulletin,:where(.report-data) .bulletin { grid-template-columns:minmax(0,1fr); gap:12px }
  :where(.report-data) .journal { grid-template-columns:minmax(0,1fr); gap:16px }
  :where(.report-data) .related>div { gap:8px }
  :where(.report-data) .related a { padding:13px }
  :where(.report-data) .press-heading { gap:4px 10px }
}
@media(max-width:620px) {
  :where(.report-data) .front-filters { gap:6px 9px; justify-content:center; padding:10px; margin-top:-56px }
  :where(.report-data) .front-filters .segment { flex:1 1 205px; min-width:0; margin:0 }
  :where(.report-data) .front-filters .segment a { padding:7px 2px; min-height:37px }
  :where(.report-data) .front-filters h2 { font-size:0.688rem; gap:7px }
  :where(.report-data) .front-filters h2 .region { font-size:0.632rem }
  :where(.report-data) .front-filters p { font-size:0.68rem; width:100%; text-align:center }
  :where(.report-data) .threshold { font-size:0.648rem }
  :where(.report-data) .press-heading span { width:100%; order:3; font-size:0.64rem }
  :where(.report-data) .press-heading a { font-size:0.696rem }
  :where(.report-data) .slides span { padding:38px 14px 12px; font-size:0.752rem }
  :where(.report-data) .headline { grid-template-columns:auto minmax(0,1fr); gap:4px 8px; padding-block:11px }
  :where(.report-data) .headline b { grid-column:1/-1; grid-row:2; font-size:0.744rem }
  :where(.report-data) .headline time { font-size:0.64rem }
  :where(.report-data) .headline>span { font-size:0.6rem; padding:2px 7px }
  :where(.report-data) .related>div { grid-template-columns:minmax(0,1fr) }
  :where(.report-data) .calendar th,:where(.report-data) .calendar td { padding:3px; font-size:0.624rem }
  :where(.report-data) .calendar a { padding:6px 3px; min-width:0; display:grid; place-items:center; min-height:38px }
  :where(.report-data) .calendar thead th { font-size:0.6rem; white-space:normal }
  :where(.report-data) .lead-aside a { display:grid; padding:9px; gap:5px; font-size:0.632rem; justify-content:center; text-align:center }
  :where(.report-data) .lead-aside b { font-size:0.816rem; overflow-wrap:anywhere }
  :where(.report-data) .related a { display:flex; flex-wrap:wrap; gap:5px 14px }
  :where(.report-data) .press-tabs { gap:5px }
}
@media(max-width:400px) {
  :where(.report-data) .front-filters h2 { font-size:0.648rem }
  :where(.report-data) .spotlight label { padding:6px; font-size:0.632rem; min-width:33px }
  :where(.report-data) .bulletin,:where(.report-data) .bulletin,:where(.report-data) .archive { padding:13px }
  :where(.report-data) .lead-aside { gap:5px }
  :where(.report-data) .lead-aside a { padding:8px 3px }
}

/* Layered depth with transform and opacity only. No timer, canvas or video. */
@keyframes meteor {
  0% { opacity:0; transform:translate3d(80px,-33px,0) rotate(-22deg) scaleX(.3) }
  4% { opacity:1 } 11% { opacity:.84 }
  19%,100% { opacity:0; transform:translate3d(-42vw,17vw,0) rotate(-22deg) scaleX(1.3) }
}
@keyframes journal-enter {
  from { opacity:0; transform:translateY(21px) scale(.977) }
  to { opacity:1; transform:none }
}
@keyframes spot {
  0%,29% { visibility:visible; opacity:1 }
  33.333%,95% { visibility:hidden; opacity:0 }
  100% { visibility:visible; opacity:1 }
}
@keyframes lift-headline { from { opacity:.1; transform:translateX(13px) } }
@keyframes cross-in { from { opacity:.3; transform:translateY(16px) } }
@media(prefers-reduced-motion:no-preference) {
  :where(.report-data) .realms [aria-current] { view-transition-name:server }
  ::view-transition-group(current-section),::view-transition-group(language),::view-transition-group(server) {
    animation-duration:.46s; animation-timing-function:var(--ease) }
  :where(.report-data) .front-filters { animation:cross-in .45s var(--ease) both }
  :where(.report-data) .slides img { transition:scale .6s var(--ease) }
  :where(.report-data) .slides a:hover img { scale:1.065 }
)css"
R"css(  :where(.report-data) .read-more,:where(.report-data) .resources a,:where(.report-data) .related a,:where(.report-data) .lead-aside a { transition:transform .32s var(--ease) }
  :where(.report-data) .kind-strip { transform-origin:left; animation:expand .95s var(--ease) both }
  :where(.report-data) .headline { animation:lift-headline .52s var(--ease) backwards }
  :where(.report-data) .headline:nth-child(2) { animation-delay:.055s }
  :where(.report-data) .headline:nth-child(3) { animation-delay:.11s }
  :where(.report-data) .headline:nth-child(4) { animation-delay:.165s }
  :where(.report-data) .headline:nth-child(5) { animation-delay:.22s }
  :where(.report-data) .rotate .roll:checked~.slides .slide { animation:spot 21s linear infinite }
  :where(.report-data) .rotate .roll:checked~.slides .s2 { animation-delay:-14s }
  :where(.report-data) .rotate .roll:checked~.slides .s3 { animation-delay:-7s }
  :where(.report-data) .rotate .hold:checked~.slides .slide,:where(.report-data) .rotate .slides:is(:hover,:focus-within) .slide {
    animation-play-state:paused!important }
  :where(.report-data) .pick:checked~.slides .slide { transition:opacity .42s,visibility .42s }
  @supports (animation-timeline:view()) {
    :where(.report-data) .bulletin,:where(.report-data) .lead-story,:where(.report-data) .archive,:where(.report-data) .resources,:where(.report-data) .related {
      animation:journal-enter linear backwards; animation-timeline:view(block); animation-range:entry 0% cover 11% }
  }
}
@media(prefers-reduced-motion:reduce) {
  :where(.report-data) .spotlight :is(.hold,.roll),:where(.report-data) .spotlight :is(.hold,.roll)+label { display:none }
}
@media print {
  :where(.report-data) .spotlight,:where(.report-data) .related,:where(.report-data) .press-tabs { display:none }
  :where(.report-data) .archive .calendar { max-height:none; overflow:visible }
  :where(.report-data) .front-filters { margin:0 }
}

/* On-demand official media. No player, prefetch or video bytes on report pages. */
:where(.report-data) .cinema { margin:32px 0; scroll-margin-top:86px }
:where(.report-data) .cinema .press-heading { margin:0 0 14px }
:where(.report-data) .reels { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:18px }
:where(.report-data) .reels:has(>:last-child:nth-child(4n)) { grid-template-columns:repeat(4,minmax(0,1fr)) }
:where(.report-data) .reel { display:flex; flex-direction:column; gap:7px; border-radius:20px; background:light-dark(#fff,#212229); color:var(--deep); min-width:0;
  box-shadow:0 9px 26px #183c7412; padding-bottom:18px; overflow:hidden }
:where(.report-data) .reel:hover,:where(.report-data) .reel:focus-visible { text-decoration:none; color:light-dark(#155fc9,#9fc4fd) }
:where(.report-data) .reel strong,:where(.report-data) .credits { padding:0 16px; overflow-wrap:anywhere }
:where(.report-data) .reel strong { line-height:1.5; font-size:0.8rem }
:where(.report-data) .reel strong:lang(ko) { word-break:keep-all }
:where(.report-data) .credits { font-size:0.648rem; font-weight:650; color:light-dark(#4e6890,#9fc4fd); margin-top:5px }
:where(.report-data) .still { position:relative; isolation:isolate; display:grid; place-items:center; overflow:hidden;
  background:#226d9f var(--winter) center/cover; aspect-ratio:16/9; width:100% }
:where(.report-data) .reel:nth-child(2n) .still { background-position:72% 25% }
:where(.report-data) .reel:nth-child(3n) .still { background-position:30% center }
:where(.report-data) .still img,:where(.report-data) .still::after { position:absolute; inset:0; height:100%; width:100%; object-fit:cover; z-index:-1 }
:where(.report-data) .still::after { content:""; background:linear-gradient(5deg,#0d234635,#0d255513) }
:where(.report-data) .still b { font-size:0.88rem; border-radius:50%; display:grid; place-items:center; width:50px; height:50px; background:#1224589e;
  color:white; border:1px solid light-dark(#fffd,#414451); padding-left:3px; box-shadow:0 0 0 5px #ffffff30 }
:where(.report-data) .channels { display:flex; justify-content:end; gap:10px 22px; flex-wrap:wrap; padding:12px 0 0; font-size:0.704rem }
@media(max-width:950px) {
  :where(.report-data) .reels,:where(.report-data) .reels:has(>:last-child:nth-child(4n)) { grid-template-columns:repeat(2,minmax(0,1fr)); gap:12px }
}
@media(max-width:640px) {
  :where(.report-data) .reels,:where(.report-data) .reels:has(>:last-child:nth-child(4n)) { grid-template-columns:1fr }
}
@media(prefers-reduced-motion:no-preference) {
  :where(.report-data) .reel,:where(.report-data) .still b,:where(.report-data) .still img { transition:transform .45s var(--ease),background-color .34s,box-shadow .34s }
  :where(.report-data) .reel:is(:hover,:focus-visible) { transform:translateY(-5px); box-shadow:0 16px 32px #20498724 }
  :where(.report-data) .reel:is(:hover,:focus-visible) b { transform:scale(1.1); background-color:#235591dd; box-shadow:0 0 0 12px #ffffff40 }
  :where(.report-data) .reel:is(:hover,:focus-visible) img { transform:scale(1.055) }
}
/* Immersive journal cover */
:root { color-scheme:light; --leaf:#f5f7fb; --type:#20293a; --dim:#596579; --sheet:#fff; --tint:#edf1fb;
  --outline:#e4e9f2; --azure:#346fee; --hover-ink:#194fac; --floating:0 6px 20px #2433630a;
  --glass:#ffffffc9; --head:#202b42; --focus:#275bee; --space:clamp(16px,3.6vw,65px) }
html[data-theme=dark] { color-scheme:dark }
@media(prefers-color-scheme:dark) { html[data-theme=auto] { color-scheme:dark } }
article,section,aside { min-width:0 }
.ico { display:inline-block; vertical-align:-.18em; flex:none; width:1.14em; height:1.14em; color:inherit }
.utilities,.utilities>a,.utilities summary { display:flex; align-items:center }
.utilities { position:relative; gap:7px; flex:none }
.utilities>a,.utilities summary { min-height:40px; justify-content:center; border-radius:12px; min-width:40px; font-size:0.872rem }
.utilities summary { gap:6px; padding:0 8px }
.utilities summary::marker,.utilities summary::-webkit-details-marker { content:""; display:none }
.utilities summary:before,.utilities summary:after { content:none!important }
.utilities summary span { font-size:0.752rem; font-weight:600 }
.utilities summary .ico:last-child { width:14px }
.utilities .language { position:relative; padding:0; margin:0; background:none; border:0; box-shadow:none; min-width:0 }
.utilities .language>div { position:absolute; right:0; top:calc(100% + 12px); min-width:150px; padding:6px; z-index:5;
  display:grid; gap:3px; background:var(--sheet); box-shadow:0 12px 48px #0d164338; border:1px solid var(--outline);
  border-radius:14px; color:var(--type); text-shadow:none }
.utilities .language>div a { padding:10px 14px; border-radius:9px; font-size:0.752rem }
.utilities .language>div a:is([aria-current],:hover) { color:var(--azure); background:var(--tint) }
.utilities>a:hover,.utilities summary:hover,.language[open] summary { background:#8493ba35 }
.front .utilities>a:hover,.front .utilities summary:hover { background:#fff3 }
.utilities .to-light { display:none }
html[data-theme=dark] .utilities .to-dark { display:none }
html[data-theme=dark] .utilities .to-light { display:flex }
@media(prefers-color-scheme:dark) {
  html[data-theme=auto] .utilities .to-dark { display:none }
  html[data-theme=auto] .utilities .to-light { display:flex }
}
.landscape :focus-visible { outline-offset:5px; outline:2px dashed currentColor }
.front .landscape { color:white; position:relative; isolation:isolate; display:grid; place-items:center;
  margin-inline:calc(50% - 50vw); height:100vh; height:100svh; min-height:455px; overflow:hidden; text-align:center;
  background:linear-gradient(#6588a5,#c393ad 44%,#644878 75%,#201d43); text-shadow:0 2px 14px #170e35b3; border-radius:0 }
.landscape>input { position:absolute; width:1px; height:1px; margin:0; opacity:0; clip-path:inset(50%) }
.scenery,.painting,.mist,.stardust,.trails { position:absolute; inset:0; pointer-events:none }
.scenery { --cover:var(--city,var(--winter)); z-index:-1; overflow:hidden }
.cover-foot .descend { white-space:nowrap }
.painting { background-image:var(--cover); inset:auto; left:50%; top:0; translate:-50% 0;
  background-size:100% 100%; background-repeat:no-repeat; width:max(108vw,248svh); aspect-ratio:2094/1208; margin-top:min(-2.5vw,-3.8svh) }
.mist { background:linear-gradient(180deg,#091d384a 0%,#11234915 24%,#1f15384d 62%,#0d132b9a 100%),
  radial-gradient(ellipse 69% 54% at 50% 52%,#1d174a4d,transparent 68%) }
#pool:checked~.scenery { --cover:var(--lake,var(--winter)) }
#tree:checked~.scenery { --cover:var(--oak,var(--winter)) }
.landscape .cover-copy { position:relative; display:grid; justify-items:center; align-content:center; width:100%;
  padding:32px 14px; margin-top:-1.2vh; user-select:text }
.cover-copy .imprint { letter-spacing:.37em; padding-left:.37em; font:600 clamp(0.496rem,1vw,0.64rem)/1.4 "Segoe UI",sans-serif;
  display:flex; align-items:center; gap:0.8rem; color:#fffbea }
.imprint::before,.imprint::after { content:""; display:block; width:42px; height:1px; background:linear-gradient(90deg,#fff0,#fff) }
.imprint::after { transform:rotate(180deg) }
.landscape h1 { font:800 clamp(2.72rem,5.75vw,4.8rem)/1.2 "PingFang SC","Microsoft YaHei UI","Microsoft YaHei",sans-serif;
  color:white; letter-spacing:.135em; padding-left:.135em; margin:13px 0 20px; text-wrap:balance;
  text-shadow:0 4px 26px #18133655,0 2px 4px #1f204119; filter:none; -webkit-text-fill-color:white }
.cover-copy .type-line { font-size:clamp(0.8rem,1.5vw,1.088rem); font-weight:500; line-height:1.5; display:flex; align-items:center;
  justify-content:center; letter-spacing:.08em; color:#fff; height:2em }
.type-line span { white-space:nowrap; overflow:hidden; max-width:100% }
.type-line:after { content:""; display:block; margin-left:3px; width:2px; height:1em; background:#fffb }
.cover-foot { position:absolute; inset:auto var(--space) max(29px,5vh); display:grid; align-items:end;
  grid-template-columns:minmax(0,1fr) 80px minmax(0,1fr); color:white }
.cover-foot a { color:inherit; display:flex; align-items:center; font-weight:600; text-decoration:none }
.film-link { gap:13px; justify-self:start; font-size:0.768rem; letter-spacing:.05em }
.film-link span { width:45px; height:45px; display:grid; place-items:center; border-radius:50%; border:1px solid #fffe;
  background:#1a2e571f; box-shadow:0 0 0 5px #ffffff12 }
.film-link svg { fill:#fff; stroke:none; width:21px; height:21px; margin-left:2px }
.cover-foot .descend { place-self:end center; flex-direction:column; gap:4px; letter-spacing:.24em; font-size:0.52rem;
  padding:5px 10px 0; line-height:1.5; text-shadow:0 1px 9px #09142a }
.descend .ico { width:30px; height:30px; stroke-width:1.65 }
.frames,.frames span { display:flex; align-items:center; justify-content:flex-end }
.frames { flex-wrap:wrap }
.frames span { font-size:0.728rem; margin-right:15px; gap:7px; font-weight:550 }
.frames em { display:none; font-style:normal; white-space:nowrap }
#dusk:checked~.cover-foot .a,#pool:checked~.cover-foot .b,#tree:checked~.cover-foot .c { display:block }
.frames label { display:grid; padding:15px 6px; place-items:center; cursor:pointer; margin:0; width:auto }
.frames i { width:7px; height:7px; background:#fff8; border-radius:7px }
.frames label:hover i,#dusk:checked~.cover-foot [for=dusk] i,#pool:checked~.cover-foot [for=pool] i,#tree:checked~.cover-foot [for=tree] i { background:white; box-shadow:0 0 15px #fff9 }
#dusk:checked~.cover-foot [for=dusk] i,#pool:checked~.cover-foot [for=pool] i,#tree:checked~.cover-foot [for=tree] i { width:27px }
.landscape:has(input:focus-visible) .frames { outline:2px dashed white; outline-offset:4px }
@media(max-width:936px) {
  .landscape h1 { font-size:clamp(2.08rem,9.7vw,3.36rem) }
  .painting { left:53% }
}
@media(max-width:640px) {
  .utilities summary { padding:0 5px; gap:3px }
  .utilities summary span { font-size:0.672rem }
  .cover-foot { inset-inline:21px; bottom:max(22px,4svh); grid-template-columns:1fr 40px 1fr }
  .film-link { font-size:0.68rem; gap:8px }
  .film-link span { height:37px; width:37px }
  .frames span { width:100%; margin:0; font-size:0.624rem }
  .frames label { padding:11px 7px }
  .cover-copy .type-line { font-size:clamp(0.656rem,3.8vw,0.864rem); letter-spacing:.04em }
  .landscape h1 { font-size:clamp(1.96rem,11.5vw,2.68rem); margin:11px 0 15px }
  .cover-copy .imprint { letter-spacing:.29em; font-size:0.512rem }
  .imprint::before,.imprint::after { width:24px }
  .cover-foot .descend { font-size:0.456rem; align-self:end }
  .painting { left:60% }
  #pool:checked~.scenery .painting { left:72% }
  #tree:checked~.scenery .painting { left:37% }
}
@media(max-width:375px) {
  .utilities summary span { display:none }
  .frames span { font-size:0.576rem }
}
@media(min-aspect-ratio:2/1) {
  .painting { top:50%; translate:-50% -40%; margin:0 }
}

/* Cover motion */
@media(max-aspect-ratio:11/10) {
  #dusk:checked~.scenery .painting { left:calc(70% - 37svh) }
}
@media(max-height:480px) {
  .front .landscape { min-height:330px }
  .cover-copy .imprint { display:none }
  .landscape h1 { font-size:2rem; margin:6px 0 10px }
  .cover-foot { bottom:3svh }
  .painting { min-width:844px; margin-top:min(-17px,-3.8svh) }
}
@media(prefers-reduced-motion:no-preference) {
  @keyframes jacket {
    from { opacity:0; transform:translateY(18px); filter:blur(5px) }
)css"
R"css(    to { opacity:1; transform:translateY(0); filter:blur(0) }
  }
  @keyframes appear-type { from { max-width:0 } to { max-width:15em } }
  @keyframes cursor { 50% { opacity:0 } }
  @keyframes wave { 0%,100% { transform:translateY(-3px) } 50% { transform:translateY(5px) } }
  @keyframes cue {
    0%,14% { box-shadow:0 0 0 0 #fff7 }
    85%,100% { box-shadow:0 0 0 15px #fff0 }
  }
  @keyframes drift {
    0% { transform:translate(0,4svh) scale(.6); opacity:0 }
    27% { opacity:.85 }
    55% { transform:translate(3vw,-8svh) scale(1.1); opacity:.48 }
    73% { opacity:.9 }
    100% { transform:translate(1vw,-20svh) scale(.6); opacity:0 }
  }
  @keyframes streak {
    0%,6% { opacity:0; transform:rotate(-29deg) translateX(0) scaleX(.12) }
    10% { opacity:.93; transform:rotate(-29deg) translateX(-16vw) scaleX(1) }
    17%,100% { opacity:0; transform:rotate(-29deg) translateX(-38vw) scaleX(.03) }
  }
  @keyframes breath { from { scale:1 } to { scale:1.043 } }
  @keyframes photograph { from { opacity:.4; scale:1.09 } to { opacity:1; scale:1 } }
  @keyframes lake-light { from { opacity:.38; scale:1.09 } to { opacity:1; scale:1 } }
  @keyframes leaves { from { opacity:.36; scale:1.09 } to { opacity:1; scale:1 } }
  @keyframes dissolve { from { opacity:0; transform:translateY(-7px) } to { opacity:1; transform:none } }
  .painting { transform-origin:50% 40%; animation:photograph 1.1s ease-out,breath 20s ease-in-out 1.1s alternate infinite }
  #pool:checked~.scenery .painting { animation-name:lake-light,breath }
  #tree:checked~.scenery .painting { animation-name:leaves,breath }
  .cover-copy .imprint,.landscape h1,.cover-foot { animation:jacket .8s var(--ease) backwards }
  .cover-copy h1 { animation-delay:.18s }
  .type-line span { animation:appear-type 1.62s steps(14,end) .65s backwards }
  .type-line::after { animation:cursor 1.1s step-end infinite }
  .cover-foot { animation-delay:.38s }
  .descend svg { animation:wave 1.7s ease-in-out infinite }
  .film-link span { animation:cue 2.85s ease-out infinite; transition:background-color .3s }
  .film-link:hover span { background:#fff4 }
  .language[open]>div,.frames em { animation:dissolve .32s var(--ease) }
  .frames i,.utilities a,.utilities summary svg:last-child {
    transition:transform .38s var(--ease),width .35s var(--ease),background-color .24s }
  .language[open] summary svg:last-child { transform:rotate(180deg) }
  .stardust i { position:absolute; width:4px; aspect-ratio:1; background:#fffbd1; border-radius:50%;
    box-shadow:0 0 6px 2px #ffd19bae; animation:drift 8.4s ease-in-out infinite; opacity:0 }
  .stardust i:nth-child(3n) { width:2px; animation-duration:6.5s; box-shadow:0 0 9px 2px #ffe0af }
  .stardust i:nth-child(4n+1) { width:6px; animation-duration:11s }
  .stardust i:nth-child(5n) { animation-duration:13s }
  #pool:checked~.scenery .stardust i { background:#d5fffc; box-shadow:0 0 7px 2px #76fbff }
  .stardust i:nth-child(1) { top:76%; left:4%; animation-delay:-4s }
  .stardust i:nth-child(2) { top:61%; left:10%; animation-delay:-2s }
  .stardust i:nth-child(3) { top:51%; left:19%; animation-delay:-3.1s }
  .stardust i:nth-child(4) { top:97%; left:16%; animation-delay:-7s }
  .stardust i:nth-child(5) { top:68%; left:24%; animation-delay:-6s }
  .stardust i:nth-child(6) { top:72%; left:36%; animation-delay:-2.4s }
  .stardust i:nth-child(7) { top:101%; left:29%; animation-delay:-4s }
  .stardust i:nth-child(8) { top:88%; left:47%; animation-delay:-3.3s }
  .stardust i:nth-child(9) { top:69%; left:71%; animation-delay:-4.6s }
  .stardust i:nth-child(10) { top:54%; left:77%; animation-delay:-1.3s }
  .stardust i:nth-child(11) { top:85%; left:61%; animation-delay:-5.7s }
  .stardust i:nth-child(12) { top:93%; left:75%; animation-delay:-2s }
  .stardust i:nth-child(13) { top:66%; left:87%; animation-delay:-5s }
  .stardust i:nth-child(14) { top:94%; left:93%; animation-delay:-1.8s }
  .stardust i:nth-child(15) { top:82%; left:81%; animation-delay:-5.4s }
  .stardust i:nth-child(16) { top:42%; left:94%; animation-delay:-4s }
  .trails i { position:absolute; width:clamp(135px,14vw,285px); height:2px; background:linear-gradient(90deg,white,transparent);
    animation:streak 14s ease-in infinite; opacity:0; transform-origin:left }
  .trails i:nth-child(1) { left:60%; top:11%; animation-delay:-.58s }
  .trails i:nth-child(2) { left:96%; top:6%; animation-delay:-6.5s; animation-duration:16s }
  .trails i:nth-child(3) { left:32%; top:22%; animation-delay:-2.8s; animation-duration:11s }
  @supports (animation-timeline:scroll()) {
    @keyframes into-book { from { translate:0 } to { translate:0 24svh } }
    @keyframes turn-page { from { opacity:1; translate:0 } to { opacity:0; translate:0 14svh } }
    .landscape .scenery { animation:into-book linear both; animation-timeline:scroll(); animation-range:0 100svh }
    .cover-copy { animation:turn-page linear both; animation-timeline:scroll(); animation-range:0 73svh }
  }
}

/* Rounded display type */
@font-face { font-family:Journal; src:url("/assets/journal-v1.woff2") format("woff2"); font-weight:500 900; font-display:swap }
:root { --book:ui-rounded,"PingFang SC","Microsoft YaHei UI","Microsoft YaHei",sans-serif;
  --round:Journal,ui-rounded,"Yuanti SC","Hiragino Maru Gothic ProN",var(--book);
 font-family:var(--book) }
:root:lang(zh-TW) { --book:ui-rounded,"PingFang TC","Microsoft JhengHei",sans-serif }
:root:lang(ja) { --book:ui-rounded,"Hiragino Maru Gothic ProN","Hiragino Sans","Yu Gothic UI","Meiryo",sans-serif;
}
.landscape h1,.cover-copy .type-line { font-family:var(--round); font-synthesis:none }
.landscape h1 { font-size:clamp(2.88rem,6.1vw,5.12rem); letter-spacing:.09em; text-indent:.09em }
.cover-copy .type-line { font-weight:600; font-size:clamp(0.84rem,1.65vw,1.24rem) }
.cover-foot .film-link,.press-heading h2,.resources h2 {
  font-family:var(--round); font-weight:700 }
@media(max-width:420px) { .landscape h1 { font-size:13.2vw } .cover-copy .type-line { font-size:4.25vw } }
)css"
R"css(
/* Solitude controls */
/* Native navigation and the journal's theme controls */
:root { --ease:cubic-bezier(.2,.82,.25,1); --paper:none; --sky:none; --winter:linear-gradient(135deg,#6b7db5,#84588b);
  scroll-padding-top:72px }
body { font-family:var(--book); margin:0; font-variant-numeric:tabular-nums }
.sr,.nav-toggle,.skip:not(:focus) { width:1px; height:1px; position:absolute; clip-path:inset(50%); padding:0; margin:0; overflow:hidden }
.skip:focus { position:fixed; z-index:1000; left:12px; top:12px; background:var(--efu-card-bg); padding:10px }
:focus-visible { outline:2px solid var(--efu-blue); outline-offset:3px }
#body-wrap :is(h1,h2,#site-name,.site-page,.home-center-title-link,.article-title) { font-family:var(--round); font-synthesis:none }
#site-name,.site-page,.utilities,.utilities a,.utilities label { display:inline-flex; align-items:center; gap:7px }
#site-name { font-size:22px; white-space:nowrap }
#site-name .ico { width:24px; height:24px }
#nav .utilities { gap:4px }
#nav .utilities :is(label,summary,a) { font-size:15px; color:inherit; justify-content:center; cursor:pointer; padding:5px 9px; border-radius:24px }
#nav .utilities :is(label,summary,a):hover { background:var(--efu-main); color:var(--efu-nav-hover-text) }
#nav .utilities .ico { width:21px; height:21px }
#nav .utilities .language { position:relative; z-index:5; margin:0; padding:0 }
#nav .language summary { line-height:1.3 }
#nav .language summary span { white-space:nowrap }
#nav .language>div { display:grid; position:absolute; top:calc(100% + 8px); right:0; color:var(--efu-fontcolor);
  border:var(--style-border-always); background:var(--efu-card-bg); box-shadow:var(--efu-shadow-border); min-width:140px; padding:8px; border-radius:12px }
#nav .language[open]>div { animation:slide-in .25s both }
#nav .language a[aria-current] { font-weight:800; background:var(--efu-secondbg) }
#nav .utilities label[for=nav-toggle] { display:none }
#wide:checked~#body-wrap #aside-content { display:none }
#wide:checked~#body-wrap :is(#post,#home) { width:100%; max-width:100%; flex:1 1 100% }
#wide:checked~#body-wrap #reader-toggle { background:var(--efu-main); color:var(--efu-white) }
#wide:focus-visible~#body-wrap #reader-toggle,#nav-toggle:focus-visible~#nav-right label[for=nav-toggle] { outline:3px solid var(--efu-main) }
#nav .menus_items .menus_item { min-width:0 }
#nav #menus .site-page[aria-current=page] { font-weight:800 }
#nav .site-page { white-space:nowrap }
#body-wrap { justify-content:flex-start }
.front:not(.second) #page-header { position:absolute; top:0; left:0; width:100%; z-index:32; color:white }
.front:not(.second) #page-header #nav { color:white; background:linear-gradient(180deg,#0d102755,transparent) }
.front:not(.second) #page-header #nav :is(#site-name,.site-page,.utilities),.post #page-header #nav :is(#site-name,.site-page,.utilities) {
  color:white; text-shadow:0 1px 6px #1026474a }
.front .landscape { margin:0; width:100%; line-height:1.5; flex:none }
.landscape :is(p,h1) { margin-block:0 }
.landscape h1 { padding-block:12px 14px }
.landscape .ico { display:inline-block; vertical-align:middle }
.landscape a { color:inherit; text-decoration:none }
#body-wrap .landscape { background:linear-gradient(135deg,#896a89,#3b6082) }
#body-wrap .scenery { z-index:0 }
.cover-copy,.cover-foot { z-index:1 }
.landscape :is(a,label) { cursor:pointer }
#view { scroll-margin-top:0 }
.front #view { padding-top:0; scroll-margin-top:64px }
#home_center { --current-theme:#847287; --current-theme-op:color-mix(in srgb,var(--current-theme) 14%,transparent);
  --current-theme-op-deep:color-mix(in srgb,var(--current-theme) 87%,transparent); line-height:2 }
.home-center-content { position:relative }
.home-center-item { position:relative; flex:1 0 20% }
.home-center-item-title a::after { content:""; position:absolute; inset:0 }
.home-center-title { opacity:0; visibility:hidden }
.home-center-title .home-center-title-link { pointer-events:auto; line-height:1.35; cursor:pointer; text-wrap:pretty }
.home-center-title-tag { display:flex; align-items:center; gap:6px }
.home-center-title-tag .ico { width:16px; height:16px }
#home_center .home-center-indicators { position:absolute; left:auto; right:21px; bottom:19px; display:flex;
  align-items:center; justify-content:center; gap:5px; color:white; z-index:12; width:auto; transform:none; margin:0; padding:0 }
.home-center-indicators label { pointer-events:auto; cursor:pointer; display:grid; place-items:center; padding:0; width:19px; height:29px; line-height:1;
  border:0; border-radius:0; background:none; transition:transform .25s ease }
.home-center-indicators .home-center-indicator::before { content:""; width:8px; height:8px; border-radius:10px; background:#ffffffa6;
  transition:width .28s,background .28s; box-shadow:0 1px 4px #14284621 }
.home-center-indicators input:focus-visible+label { outline:2px solid #fff }
.home-center-indicators input:checked+label::before { width:19px; background:#fff }
.home-center-indicators :checked+label .ico { fill:white }
.home-center-indicators label:last-child { margin-left:6px }
.home-center-banner-item { --home-center-theme:var(--picture-color); --home-center-theme-op-deep:var(--picture-color) }
.home-center-banner-item .home-center-cover img { object-position:center 35% }
.home-center-title,.home-center-banner-item { transition:opacity .35s,visibility .35s }
.home-center-item-icon .ico { color:#898a93 }
.home-center-item .home-center-item-title a { text-overflow:ellipsis; display:block }
.home-center-content:has(#select-1:checked) .story-1,.home-center-content:has(#select-2:checked) .story-2,
.home-center-content:has(#select-3:checked) .story-3,.home-center-content:has(#select-4:checked) .story-4,
.home-center-content:has(#select-5:checked) .story-5 { visibility:visible; opacity:1 }
.home-center-content:has(#select-1:checked) .home-center-item.story-1,.home-center-content:has(#select-2:checked) .home-center-item.story-2,
.home-center-content:has(#select-3:checked) .home-center-item.story-3,.home-center-content:has(#select-4:checked) .home-center-item.story-4,
.home-center-content:has(#select-5:checked) .home-center-item.story-5 { background:#ffffff27 }
.home-center-content:has(#auto-focus:checked) .story-1 { visibility:visible; opacity:1 }
@keyframes feature-show {
  0%,17.5% { opacity:1; visibility:visible }
  20%,97.5% { opacity:0; visibility:hidden }
  100% { opacity:1; visibility:visible }
}
@keyframes story-light { 0%,17.5%,100% { background:#ffffff27 } 20%,97.5% { background:#0000001f } }
@keyframes story-color {
  0%,17.5%,100% { background-color:#847287 } 20%,37.5% { background-color:#547965 }
  40%,57.5% { background-color:#98784b } 60%,77.5% { background-color:#9466a0 } 80%,97.5% { background-color:#785547 }
}
@media(prefers-reduced-motion:no-preference) {
  #home_center .story-1 { --offset:0s }
  #home_center .story-2 { --offset:-24s }
  #home_center .story-3 { --offset:-18s }
  #home_center .story-4 { --offset:-12s }
  #home_center .story-5 { --offset:-6s }
  .home-center-content:has(#auto-focus:checked) :is(.home-center-banner-item,.home-center-title) { animation:feature-show 30s var(--offset) linear infinite }
  .home-center-content:has(#auto-focus:checked) .home-center-item { animation:story-light 30s var(--offset) linear infinite }
  .home-center-content:has(#auto-focus:checked) .home-center-right { animation:story-color 30s linear infinite }
  .home-center-content:is(:hover,:has(a:focus-visible)) :is(.home-center-banner-item,.home-center-title,.home-center-right,.home-center-item) { animation-play-state:paused!important }
}
@media(max-width:985px) {
  #nav .utilities #reader-toggle { display:none }
  #nav .utilities label[for=nav-toggle] { display:flex }
  #nav .utilities label,#nav .utilities summary,#nav .utilities>a { padding-inline:6px }
  #page-header #nav #nav-group { padding-inline:14px; justify-content:space-between }
  #nav #menus { display:none!important }
  #nav-toggle:checked~#menus { display:flex!important; position:absolute; left:10px; top:53px; width:calc(100% - 20px);
    background:var(--efu-card-bg); border-radius:16px; padding:8px; box-shadow:0 10px 44px #16203c27; animation:slide-in .28s both }
  #nav #menus .menus_items { display:grid!important; grid-template-columns:repeat(3,minmax(0,1fr)); width:100%; gap:5px }
  #nav .menus_items .menus_item { display:flex!important; align-items:center; justify-content:center; padding:0!important; margin:0!important }
  #page-header #nav #menus .menus_item .site-page { color:var(--efu-fontcolor)!important; text-shadow:none!important; height:46px;
    line-height:1.25; white-space:normal; text-align:center; font-size:14px; padding:4px }
}
@media(max-width:768px) {
  #home_center .home-center-indicators { left:15px; bottom:10px; right:auto; gap:7px }
  #home_center .home-center-title { bottom:53px; height:auto; left:18px; right:12px; width:auto; max-width:none }
  #home_center .home-center-title-link { font-size:20px; line-height:1.3; -webkit-line-clamp:3 }
  #home_center .home-center-banner { display:block; width:100%; transform:none }
  #home_center .home-center-banner-item { position:absolute; inset:0; flex:none; width:100% }
  #category-bar { overflow:visible; flex-wrap:wrap; gap:7px }
  #category-bar .category-bar-items { flex-wrap:wrap; overflow:visible; gap:6px; padding:0 }
  #category-bar .category-bar-item { margin:0 }
  #category-bar .category-bar-item a { font-size:14px; padding:5px 10px; min-height:35px }
  #category-bar .category-bar-more-group { display:none }
  #site-name { font-size:18px }
  #nav .utilities summary span { display:none }
  #nav .utilities { margin-left:auto }
}
)css"
R"css(
/* Article reading and daily records */
body { --ink:var(--efu-fontcolor); --line:var(--efu-card-border); --muted:var(--efu-secondtext);
  --blue:var(--efu-blue); --link:var(--efu-blue); --paperwhite:var(--efu-card-bg); --shadow:none; --card:none; --accent:var(--efu-main) }
.report-data { display:grid; width:100%; max-width:100%; grid-template-columns:minmax(0,1fr); gap:18px; min-width:0;
  color:var(--efu-fontcolor); font-size:16px; line-height:1.55 }
.report-data :is(h2,h3,p) { margin:0 }
.report-data>* { min-width:0; max-width:100% }
#body-wrap .layout :is(#home,#post,article,.home-layout-row,.recent-posts) { min-width:0 }
#body-wrap #post .report-data .panel { box-shadow:none; background:none; border:0; padding:1rem 0; border-radius:0; border-top:var(--style-border-always) }
#body-wrap #post .report-data .filters { padding:0; background:none; border:none; box-shadow:none; position:relative; margin:0 }
#card-toc .chapters { display:grid; gap:4px }
#card-toc .chapters a { color:var(--efu-fontcolor); font-size:15px; padding:2px 12px; border-radius:8px }
@container(max-width:385px) {
  #body-wrap #post .report-data .breakdown table { display:block; max-width:100% }
  #body-wrap #post .report-data .breakdown tbody { display:grid; grid-template-columns:minmax(0,1fr) }
  #body-wrap #post .report-data .breakdown tbody tr { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)) }
  #body-wrap #post .report-data .breakdown tr :is(td,th) { min-width:0; white-space:normal; overflow-wrap:anywhere; text-align:left; padding:3px 0 }
}
#card-toc .chapters a:hover { background:var(--efu-main); color:#fff }
.rise { display:none }
#home .recent-post-info { min-width:0 }
#home .post_cover { position:relative }
#home .report-wild .post_cover img,#home .report-hatch .post_cover img { position:absolute; left:-18%; top:-9%; width:136%; max-width:none; height:147%; object-position:center top }
#home_center .home-center-banner-item img { width:100%; height:100%; object-fit:cover }
#card-widget-calendar .item-content { display:flex; align-items:center; gap:8px }
#calendar-area-left { display:grid; align-items:center; justify-items:center; line-height:1.6; font-size:13px }
#calendar-date { font:700 34px/1.3 var(--round) }
#calendar-area-right { flex:1 }
#calendar-main { display:grid; grid-template-columns:repeat(7,1fr); text-align:center; font-size:13px; line-height:1.8 }
#calendar-main :is(a,span) { display:block; color:inherit }
#calendar-main .today, #calendar-main a:hover { background:var(--efu-main); color:var(--efu-white); border-radius:50% }
#calendar-main span { opacity:.52 }
.contents-mobile { display:none }
@media(max-width:1100px) { .contents-mobile { display:block } }
@media(min-width:1001px) {
 .report-data :is(.pair,.grades,.cardgrid) { gap:14px }
}
#footer_deal .deal_link { display:grid; place-items:center }
#st-footer .footer-group a { display:block }
#aside-content .card-content .avatar img { background:var(--efu-white) }
#aside-content .card-content .avatar .guide-pet { display:grid; place-items:center; font-size:52px }
#body-wrap #home .recent-post-item:hover .article-title { color:var(--efu-main) }
#home #pagination .page-number { min-width:42px; width:auto; white-space:nowrap; padding-inline:13px }
#home .recent-posts .tags small { margin-left:4px }
#content-inner .extras { margin-block:16px; max-width:100% }
)css"
R"css(
/* Journal report typography */
/* Separate control states from generic theme form decorations. */
#nav.show { position:absolute }
.front #view { scroll-margin-top:12px }
#body-wrap input:is([type=radio],[type=checkbox])+label:before { display:none }
#body-wrap .home-center-indicators input+label.home-center-indicator::before {
  display:block; width:8px; height:8px; border:0; margin:0; background:#fffc; border-radius:12px }
#body-wrap .home-center-indicators input:checked+label.home-center-indicator::before { width:19px; background:white }
#home_center .home-center-title { width:calc(100% - 60px); max-width:calc(100% - 60px) }
#home_center .home-center-title-link { text-shadow:0 1px 7px #0b13367d; font-size:clamp(1.12rem,2.3vw,1.52rem) }
#home_center .home-center-mask { height:67%; background:linear-gradient(to top,#111a3bd9,#16163463 62%,transparent) }
#home_center .home-center-title-tag { text-shadow:0 1px 3px #15274c85 }
#home .article-meta-wrap .tags,.article-meta-wrap .tags .article-meta__tags { display:flex; flex-wrap:wrap; align-items:baseline; overflow:visible; gap:4px }
#home .recent-post-info .tags .article-meta__tags { white-space:normal; height:auto; line-height:1.6; font-size:14px; font-weight:500 }
#home .article-meta-wrap { flex-wrap:wrap; gap:4px; height:auto; align-items:center }
#home .article-meta-wrap .tags .tags-punctuation { display:inline; opacity:.52; margin:0 }
#home .article-meta-wrap .post-meta-date { font-size:14px; font-weight:400 }
#home #pagination:not(.pagination-post) .page-number { flex:0 0 auto; width:auto; min-width:40px; padding-inline:13px; display:inline-grid; place-items:center }
#home #pagination:not(.pagination-post) .pagination { display:flex; justify-content:center; align-items:center; flex-wrap:wrap; gap:9px; margin:18px auto }
#home #pagination:not(.pagination-post) { display:flex; width:100%; height:auto }
#card-widget-calendar { padding:16px }
#calendar-main a,#calendar-main span { line-height:1.8; width:auto; font-size:12px }
#calendar-date { color:var(--efu-main) }
#calendar-area-left { white-space:nowrap }
#calendar-main a:focus-visible { outline-offset:0 }
#calendar-main a:hover,#calendar-main .today { color:var(--efu-fontcolor); background:var(--efu-main) }
#aside-content .card-info .social-icon { color:white }
#body-wrap #post .report-data a { color:var(--efu-fontcolor); border-bottom:0; text-decoration:none }
#body-wrap #post .report-data .text-link { color:var(--efu-main); text-decoration:underline; text-underline-offset:.2em; font-weight:600 }
#body-wrap #post .report-data .front-filters { background:transparent; margin:0; padding:0; border:none; box-shadow:none; border-radius:0 }
#post .report-data :is(.panel,.pair,.overview,.brief,.filters,.metric,.segment,.wave-strip,.grade-link,.tile,.related,.bulletin,.cinema,.resources) {
  box-shadow:none; background:transparent; border-radius:0; border:none; color:var(--efu-fontcolor) }
#post .report-data :is(.bulletin,.cinema,.resources,.related) { padding:0 }
#post .report-data :is(.press-heading,.panel-title,.resources,.related,.cinema,.scope,.about) h2 { color:var(--efu-fontcolor); font-size:1.06rem;
  margin:0; padding:0; border:none; font-weight:700 }
#post .report-data :is(.panel-title,.press-heading,.scope,.resources,.related,.about) h2:before { display:none }
#post .report-data .scope { gap:12px; border-top:var(--style-border-always); padding-top:15px; margin:0 }
#post .report-data :is(.scope,.context,.brief,.note,.panel-title,.about,.press-heading) :is(span,p,strong) { color:var(--efu-secondtext) }
#post .report-data :is(.segment,.modes) { padding:0; margin:0; gap:6px; align-items:center; justify-content:flex-start }
#post .report-data .segment a,#post .report-data .press-tabs label,#post .report-data .spotlight label {
  background:var(--efu-card-bg); border:var(--style-border-always); padding:6px 14px; font-size:14px;
  color:var(--efu-fontcolor); line-height:1.6; border-radius:24px; box-shadow:none }
#post .report-data .segment a:before { display:none }
#post .report-data :is(.segment,.modes) a:is([aria-current],:hover),#post .report-data .filters button,
#post .report-data :is(.spotlight,.press-tabs) input:checked+label { background:var(--efu-main); color:white; border-color:var(--efu-main) }
#post .report-data .segment.source { border-top:var(--style-border-always); padding-top:14px }
#post .report-data .filters { display:flex; flex-wrap:wrap; gap:12px; align-items:center; justify-content:flex-start }
#post .report-data .overview { gap:0; background:var(--efu-secondbg); padding:17px 4px; border-radius:12px }
#post .overview .metric { padding:0 15px; display:flex; flex-direction:column; align-items:flex-start; justify-content:flex-start;
  min-height:0; overflow-wrap:anywhere; outline:0; transform:none; text-align:left; margin:0; border-right:var(--style-border-always) }
#post .overview .metric:last-child { border:0 }
#post .overview .metric::after,#post .overview .metric::before,.report-data .no-art { display:none }
#post .overview .metric :is(h3,span) { max-width:none; width:auto; color:var(--efu-secondtext); font-size:14px; font-weight:450; padding:0;
  margin:0; line-height:1.5; height:auto; white-space:normal }
#post .overview .metric p { margin:6px 0; font-size:1.18rem; color:var(--efu-fontcolor); line-height:1.4 }
#post .overview .metric:is(:hover,[aria-current]) p { color:var(--efu-main) }
#post .overview .metric :is(img,.guide-pet) { position:relative; width:32px; height:32px; opacity:1; z-index:auto; inset:auto; margin:5px 0 }
#post .overview .metric span.guide-pet:has(img) { width:34px; margin:0 }
#post .report-data :is(.brief,.wave-strip,.context,.grade-link) { display:flex; flex-wrap:wrap; align-items:center; gap:10px }
#post .brief>a { flex:1 1 160px; min-width:0; display:flex; align-items:center; flex-wrap:wrap; gap:8px; border:0;
  color:var(--efu-fontcolor); background:none; padding:0; min-height:0 }
#post .brief>a strong { color:var(--efu-main) }
#post .report-data .pair { grid-template-columns:minmax(0,1fr); gap:16px }
#post .report-data .breakdown { gap:24px; min-width:0 }
#post .report-data :is(th,td) { font-size:14px; max-width:none; line-height:1.6 }
#post .report-data table { margin:0; display:table; width:100%; max-width:100%; border:0; border-radius:0; min-width:0;
  box-shadow:none; border-collapse:collapse }
#post .report-data a.slide { color:white }
#post .report-data :is(.headline,.resources a) { font-weight:500 }
#post .report-data .headline { border-bottom:var(--style-border-always) }
#post .report-data .headline:last-child { border:0 }
#post .report-data .bulletin { grid-template-columns:minmax(0,1fr); gap:16px }
#post .report-data .bulletin .spotlight { position:relative; top:auto; width:100% }
#post .report-data .spotlight .slides { aspect-ratio:2.3 }
#post .report-data .press-heading { flex-wrap:wrap }
#post .report-data .panel-title { flex-wrap:wrap }
#post .report-data .about p { margin:10px 0; line-height:1.85 }
#post .report-data .about h3 { font-size:.92rem; margin:1em 0 0; color:var(--efu-fontcolor) }
.post .post-cover-aside { overflow:hidden }
.post .post-cover-aside .post-cover-aside-link { overflow:hidden; display:block; border-radius:inherit; width:100%; max-width:100% }
#post-cover.post-cover-aside-img { width:100%; height:100%; object-fit:cover }
body:is(.wild,.hatch,.articles) #post-cover.post-cover-aside-img { transform-origin:50% 20%; scale:1.39; object-position:50% top }
#post #pagination.pagination-post { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:8px; position:relative; z-index:auto;
  width:100%; height:auto; margin:22px auto; background:none; padding:0 }
#post .pagination-post>div { position:relative; overflow:hidden; border-radius:12px; min-width:0; width:100%; height:auto; background:var(--efu-main) }
#post .pagination-post>div>a { position:relative; display:flex; align-items:center; min-height:140px; padding:20px; text-decoration:none; color:white }
#post .pagination-post .cover { position:absolute; inset:0; width:100%; height:100%; object-fit:cover; opacity:.44; transition:scale .6s var(--ease) }
#post .pagination-post>div:hover .cover { scale:1.12 }
#post .pagination-post .pagination-info { position:relative; z-index:1; line-height:1.45; font-weight:700; text-shadow:0 1px 6px #1314238c }
#post .pagination-post .label { font-size:14px; font-weight:400 }
#post .pagination-post .next-post>a { text-align:right; justify-content:flex-end }
@media(max-width:1150px) {
  #post .report-data .overview { grid-template-columns:repeat(2,minmax(0,1fr)); gap:16px 0 }
}
@media(max-width:768px) {
  #body-wrap .layout#content-inner.layout--home .home-category-bar { margin-inline:0; width:100%; padding:0 16px }
  #home_center .home-center-content { height:240px }
  #home_center .home-center-title { width:auto; max-width:none; left:17px }
  #home_center .home-center-title-link { font-size:19px }
  #category-bar .category-bar-items.home { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); width:100%; gap:6px }
  #category-bar .category-bar-item { justify-content:center; width:100% }
  #category-bar .category-bar-item a { display:flex; width:100%; justify-content:center }
  #category-bar .split { display:none }
  #home .article-meta-wrap .tags { max-width:100%; flex:1 1 100% }
  #home .recent-post-info-top-tips { display:flex; gap:4px }
  #home .recent-post-item .recent-post-info { height:auto; padding:18px; gap:10px }
  #home .recent-post-info-top .article-title { font-size:18px; margin:0 }
  #home .post-meta-date { margin-left:auto }
  #home .recent-post-item .post_cover { height:auto; aspect-ratio:2.15 }
  #post .report-data .filter { padding:0 }
  #post #pagination.pagination-post { grid-template-columns:minmax(0,1fr) }
  #post .report-data .segment a { font-size:13px; padding:6px 7px }
  #post .report-data .pair .breakdown { grid-template-columns:minmax(0,1fr); justify-items:center }
  #post .report-data .overview .metric { padding-inline:10px }
  #post .report-data :is(th,td) { font-size:13px }
  #post .report-data .spotlight .slides { aspect-ratio:1.65 }
  .contents-mobile summary,.contents-mobile a { padding:6px 12px; display:inline-flex; align-items:center; gap:6px; font-size:14px }
  .contents-mobile .chapters { display:flex; flex-wrap:wrap }
  .contents-mobile summary { background:var(--efu-secondbg); border-radius:22px }
  #content-inner .extras { padding-inline:15px }
}
)css"
R"css(
/* Reading, history and mobile tools */
#page-header.not-top-img { position:relative }
#body-wrap #post .report-data .segment a:is([aria-current],:hover),#body-wrap #post .report-data .modes a[aria-current] { color:#fff }
#body-wrap #post .report-data .breakdown table { width:100%; min-width:0; table-layout:auto; font-size:14px }
#body-wrap .report-data .daily { overflow:auto }
#body-wrap .report-data .daily table { width:100%; max-width:100%; display:table; min-width:0 }
@container(max-width:1100px) {
  #body-wrap .report-data .daily table { display:block }
  #body-wrap .daily :is(th,td) { padding:6px 5px; white-space:normal; font-size:13px }
}
@container(max-width:950px) {
  #body-wrap .report-data .daily table .count { display:block }
  #body-wrap .daily td:before { margin-right:4px }
  #body-wrap .report-data .daily table tr { width:100%; min-width:0; grid-template-columns:repeat(2,minmax(0,1fr)) }
}
@container(max-width:385px) {
  #body-wrap #post .report-data .breakdown table { display:block; max-width:100% }
  #body-wrap #post .report-data .breakdown tbody { display:grid; grid-template-columns:minmax(0,1fr) }
  #body-wrap #post .report-data .breakdown tbody tr { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)) }
  #body-wrap #post .report-data .breakdown tr :is(td,th) { min-width:0; white-space:normal; overflow-wrap:anywhere; text-align:left; padding:3px 0 }
}
#card-toc .chapters a:hover { background:var(--efu-main); color:white }
#card-toc .item-headline .ico { margin-right:8px }
#card-toc .item-headline { padding-bottom:8px }
#aside-content .card-tag-cloud::after { display:none }
#aside-content .card-tag-cloud a { color:var(--efu-fontcolor); text-decoration:none }
#aside-content .card-tag-cloud a:hover { color:var(--efu-main) }
#aside-content .card-info .card-content { background:var(--efu-main) }
.post #aside-content .card-info { --efu-theme:var(--efu-main) }
#body-wrap .article-container .report-data .no-art { display:none }
#nav #nav-right.utilities>a { color:inherit }
#page-header #nav #nav-group { height:60px }
#page-header #nav #nav-right.utilities { overflow:visible }
#page-header #nav #nav-right.utilities .language summary { color:inherit }
#page-header #nav #nav-right.utilities .language summary:hover { background:var(--efu-main); color:var(--efu-nav-hover-text) }
#page-header #nav #nav-right.utilities .language>div { padding:6px }
@media(max-width:985px) {
  #page-header #nav #nav-right.utilities label[for=nav-toggle] { width:40px; height:40px; align-items:center }
  #page-header #nav #nav-group:has(.language[open]) #nav-toggle:checked~#menus { top:202px }
}
.front:not(.second) #nav .language a,.post #nav .language a { color:var(--efu-fontcolor); text-shadow:none }
#home #recent-posts { width:100%; min-width:0 }
#home .recent-post-item:hover { border-color:var(--efu-main) }
#home .recent-post-item .article-title { overflow-wrap:anywhere }
#home .recent-post-item .tags .tags-punctuation { color:var(--efu-secondtext); font-weight:800 }
#home .journal-log { width:100%; max-width:100% }
#home .journal-log :is(.lead-story,.archive),.front .extras :is(.editor-note,.cinema) {
  border-radius:12px; background:var(--efu-card-bg); border:var(--style-border-always);
  box-shadow:var(--efu-shadow-light2black); padding:clamp(16px,2.4vw,32px) }
#home .journal-log :is(h2,p,b,strong,.overline),.front .extras :is(h2,p,.threshold,.credits,.channels a,.press-heading a) {
  color:var(--efu-fontcolor) }
#home .journal-log .overline { color:var(--efu-secondtext) }
#home .journal-log .lead-aside a { border-radius:9px; color:var(--efu-fontcolor); font-size:14px;
  background:var(--efu-secondbg); border:var(--style-border-always); text-decoration:none }
#home .journal-log .lead-aside a:hover { border-color:var(--efu-main) }
#home .journal-log .lead-aside b { font-size:18px }
#home .journal-log .calendar { background:var(--efu-card-bg) }
#home .journal-log .calendar thead th { background:var(--efu-secondbg); color:var(--efu-fontcolor) }
#home .journal-log .calendar td,#home .journal-log .calendar th { border-bottom:var(--style-border-always) }
#home .journal-log .calendar a { color:var(--efu-fontcolor); background:linear-gradient(to left,var(--efu-theme-op) var(--amount),transparent var(--amount)) }
#home .journal-log .calendar a:hover { background:var(--efu-main) }
#home .journal-log .calendar tbody tr:hover { background:var(--efu-secondbg) }
#body-wrap #post #pagination.pagination-post>div { display:block; flex:none; width:100%; margin:0 }
#body-wrap #post #pagination.pagination-post>div>a { display:flex; align-items:center; overflow:hidden; padding:18px; width:100%; height:144px }
#body-wrap #post #pagination.pagination-post .pagination-info { position:relative; padding:0; margin:0; inset:auto; transform:none; width:auto; min-width:0; max-width:100%; color:white }
#body-wrap #post #pagination.pagination-post :is(.label,.info) { color:white; padding:0; border:0; margin:0; white-space:normal; line-height:1.6; height:auto; overflow-wrap:anywhere }
#body-wrap #post #pagination.pagination-post img.cover { position:absolute; inset:0; width:100%; height:100%; object-fit:cover }
#body-wrap #post #pagination.pagination-post>div:hover .cover { scale:1.1 }
@media(max-width:768px) {
  #home_center :is(.home-center-left,.home-center-banner) { height:100% }
  #body-wrap .report-data .breakdown table :is(td,th) { padding:6px 2px; font-size:12px; white-space:normal }
  #body-wrap .report-data .breakdown table .large-n { white-space:normal }
  #home .journal-log .lead-aside { grid-template-columns:repeat(2,minmax(0,1fr)) }
  #home .journal-log .lead-aside a { flex-wrap:wrap; padding:9px 11px }
  #home .journal-log .calendar table { font-size:13px }
  #home .journal-log .calendar :is(th,td) { padding-inline:4px }
  #home .journal-log .calendar a { min-width:40px; padding-inline:2px }
  #body-wrap .report-data .daily { overflow:auto }
  #body-wrap #post #pagination.pagination-post>div>a { height:105px; min-height:105px }
  #body-wrap #post .report-data .filters .segment { gap:4px }
  #body-wrap #post .report-data .filters .segment a { min-height:36px; white-space:normal; line-height:1.25 }
  #body-wrap #post .report-data .filters .period { grid-template-columns:repeat(4,minmax(0,1fr)) }
  #body-wrap #post .report-data .segment { min-width:0 }
}
#footer #st-footer { gap:24px; flex-wrap:wrap }
#footer #st-footer .footer-group .footer-item { color:var(--efu-fontcolor); line-height:2.15 }
#footer-bar .footer-bar-links,#footer-bar .footer-bar-right { display:flex; flex-wrap:wrap; gap:8px 12px }
#footer-bar .footer-bar-link { margin:0; white-space:normal }
#footer #footer_deal a { cursor:pointer; display:flex; align-items:center; justify-content:center }
#footer #footer_mini_logo { border-radius:50%; background:var(--efu-card-bg); overflow:hidden }
#footer #footer_mini_logo img { width:100%; height:100%; object-fit:contain }
#footer .deal_link .ico { color:var(--efu-card-bg) }
@media(max-width:650px) {
  #footer #st-footer { padding:20px; gap:16px; justify-content:flex-start }
  #footer #footer-bar { padding-inline:16px }
  #footer-bar .footer-bar-links,#footer-bar .footer-bar-right { justify-content:center; text-align:center }
}
.read-track { position:fixed; left:0; top:0; right:0; height:3px; z-index:99; pointer-events:none; background:var(--efu-main);
  transform:scaleX(0); transform-origin:left }
.dock,.rise { z-index:61; position:fixed; bottom:max(18px,env(safe-area-inset-bottom)); right:16px; display:none; line-height:1.4 }
.rise { bottom:calc(50px + max(18px,env(safe-area-inset-bottom))) }
.dock summary,.rise,.dock details>div { display:flex; align-items:center; justify-content:center; width:40px; height:40px;
  color:var(--efu-fontcolor); background:var(--efu-card-bg); border:var(--style-border-always); box-shadow:var(--efu-shadow-border);
  border-radius:32px; cursor:pointer }
.dock summary::-webkit-details-marker { display:none }
.dock details>div { position:absolute; bottom:0; right:50px; width:max-content; overflow:hidden }
.dock details[open]>div { animation:slide-in .28s both }
.dock details>div a { display:flex; align-items:center; gap:5px; padding:9px 13px; font-size:14px; color:inherit }
.dock summary:hover,.rise:hover,.dock details a:hover,.dock details[open] summary { background:var(--efu-main); color:var(--efu-white) }
.dock details>div a span { white-space:nowrap }
.rise { display:none }
@keyframes reading { from { transform:scaleX(0) } to { transform:scaleX(1) } }
@keyframes surface { from { opacity:0; visibility:hidden; translate:0 16px } to { opacity:1; visibility:visible; translate:0 } }
@supports (animation-timeline:scroll()) {
  .read-track { animation:reading linear both; animation-timeline:scroll(root block) }
  .dock,.rise { display:grid; animation:surface linear both; animation-timeline:scroll(root block); animation-range:440px 610px }
}
@media(max-width:620px) {
  .dock,.rise { right:8px }
  .dock details>div { height:58px; padding-inline:3px; border-radius:22px; max-width:calc(100vw - 70px) }
  .dock details>div a { flex-direction:column; gap:3px; font-size:12px; padding:10px; min-width:0; width:min(60px,14.5vw) }
  .dock a .ico { width:19px; height:19px }
}
@media(prefers-reduced-motion:reduce) {
  :where(html,body) { scroll-behavior:auto!important }
  *,*::before,*::after { transition-duration:0s!important; animation:none!important }
  .read-track { display:none }
  .rise,.dock { display:grid }
  .home-center-content:has(#auto-focus:checked) .story-1 { opacity:1; visibility:visible }
  .home-center-indicators label:last-child { display:none }
}
@media print { .dock,.rise,.read-track { display:none } }
)css"
R"css(
/* Observation archive */
#home .journal-log .lead-story { overflow:hidden; --inset:clamp(16px,2.4vw,32px) }
#home .journal-log .lead-story .field-photo { display:block; position:relative; grid-column:1/-1;
  margin:calc(-1 * var(--inset)) calc(-1 * var(--inset)) 0; height:clamp(128px,15vw,192px);
  overflow:hidden; background:var(--efu-secondbg) }
.field-photo img { display:block; width:100%; height:100%; object-fit:cover; object-position:50% 59%; transition:scale .6s }
.field-photo:hover img { scale:1.06 }
.field-photo span { position:absolute; bottom:12px; right:14px; display:flex; align-items:center; gap:6px; font-size:14px;
  padding:4px 12px; color:white; background:#0a1b38aa; border-radius:20px }
#home .journal-log a.read-more { background:var(--efu-fontcolor); color:var(--efu-card-bg); border-radius:30px }
#home .journal-log a.read-more:hover { background:var(--efu-main); color:var(--efu-nav-hover-text); text-decoration:none }
#home .journal-log .calendar tbody th { padding-left:22px; position:relative }
#home .journal-log .calendar tbody th::before { content:""; position:absolute; top:0; bottom:0; left:8px; width:2px; background:var(--efu-secondbg) }
#home .journal-log .calendar tbody th::after { content:""; position:absolute; top:calc(50% - 5px); left:4px;
  width:10px; height:10px; border-radius:50%; border:3px solid var(--efu-main); background:var(--efu-card-bg);
  transition:transform .25s }
#home .journal-log .calendar tbody tr:hover th::after { transform:scale(1.35); background:var(--efu-main) }
#home #archive .calendar { max-height:none; overflow:visible }
#home #archive .calendar table { display:table; width:100%; min-width:0; overflow:visible }
#home #archive .calendar thead th { top:0; z-index:1 }
@media(max-width:690px) {
  #home #archive .calendar table { display:block }
  #home #archive .calendar thead { position:absolute; width:1px; height:1px; clip-path:inset(50%); overflow:hidden }
  #home #archive .calendar tbody { display:block; width:100% }
  #home #archive .calendar tbody tr { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:6px 10px;
    padding:10px 0; border-bottom:var(--style-border-always); align-items:start }
  #home #archive .calendar tbody th { grid-column:1/-1; padding-block:3px; font-size:16px }
  #home #archive .calendar tbody :is(th,td) { border:0; min-width:0; text-align:left }
  #home #archive .calendar td { display:grid; grid-template-columns:minmax(0,1fr); gap:2px; padding:0; font-size:14px;
    white-space:normal; overflow-wrap:anywhere; justify-items:stretch }
  #home #archive .calendar td::before { content:attr(data-head); color:var(--efu-secondtext); font-size:13px }
  #home #archive .calendar td a { display:flex; width:100%; white-space:normal; overflow-wrap:anywhere;
    font-size:15px; padding:6px; justify-content:start; min-height:36px }
  #home #archive .calendar td:not(:has(a)) { color:var(--efu-secondtext) }
}
)css"
R"css(
/* Published observations by week */
#post .report-data .small-sample { display:flex; gap:8px; align-items:center; margin:12px 0;
  padding:8px 12px; border-radius:8px; background:var(--efu-theme-op); color:var(--efu-fontcolor); font-size:15px }
#post .report-data .week-compare { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:10px; margin:20px 0 }
#post .report-data .week-compare a { display:block; min-width:0; font-size:14px;
  line-height:1.6; padding:clamp(8px,1vw,16px); border:var(--style-border-always); border-radius:12px;
  color:var(--efu-fontcolor); overflow-wrap:anywhere }
#post .report-data .week-compare a:hover { text-decoration:none; border-color:var(--efu-main); background:var(--efu-theme-op) }
#post .week-compare :is(small,span) { display:block; color:var(--efu-secondtext); font-size:13px }
#post .week-compare strong { display:block; font-size:22px; font-variant-numeric:tabular-nums; margin:5px 0 0 }
)css";

inline const std::string styles = std::string(solitude).append(reportStyles);

// Public cache revision only. URLs remain local when illustration hosting changes.
inline std::string Revision(std::string_view data) {
    return std::to_string(data.size()) + "-" + std::to_string(std::hash<std::string_view>{}(data));
}

inline const std::string& StyleRevision() {
    static const auto revision = Revision(styles);
    return revision;
}

} // namespace kibo::web
