#pragma once

#include "solitude.hpp"
#include "atlas_style.hpp"

#include <functional>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace kibo::web {

// Use the array extent. Computing the string length in a C++20 constant
// expression can exceed GCC's default constexpr iteration limit.
inline constexpr char reportStyles[] = R"css(:where(.report-data) h2,:where(.report-data) h3,:where(.report-data) p,:where(.report-data) fieldset,:where(.report-data) legend { margin:0 }
:where(.report-data) :is(img,.guide-pet) { object-fit:contain; vertical-align:middle; max-width:100% }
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
.map-days{margin:16px 0;font-variant-numeric:tabular-nums}
.map-days summary{cursor:pointer;font-weight:650;padding:10px 0}
.map-days>div{overflow-x:auto}.map-days table{width:100%;border-collapse:collapse}
.map-days :is(td,th){padding:9px 6px;text-align:right;border-bottom:1px solid #7593aa38}
.map-days :is(td,th):first-child{text-align:left;white-space:nowrap}
.map-days tbody tr:hover{background:#50a8b016}
.map-days p{font-size:.88em;opacity:.84}
@media(max-width:580px){.map-days :is(td,th){padding:8px 3px;font-size:12px}}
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
:where(.report-data) table { border-collapse:collapse; width:100%; font-size:0.72rem }
:where(.report-data) td,:where(.report-data) th { text-align:right; border-bottom:1px solid light-dark(#e3ecf4,#414451); padding:9px 4px; font-weight:500 }
:where(.report-data) th:first-child { text-align:left }
:where(.report-data) thead th { color:light-dark(#4b637e,#9fc4fd); font-size:0.656rem; font-weight:600 }
:where(.report-data) th a { color:var(--link); font-weight:600; display:inline-block }
:where(.report-data) .dot { display:inline-block; width:10px; height:10px; background:var(--color); border-radius:50%; margin-right:6px }
:where(.report-data) .pair .note { margin-top:14px }
:where(.report-data) .bands { display:grid; gap:13px; margin:24px 0 21px }
:where(.report-data) .bands>div { display:grid; grid-template-columns:3.6rem minmax(25px,1fr) minmax(2.4rem,auto) 3.28rem;
  align-items:center; gap:10px; font-size:0.72rem }
:where(.report-data) .bands>div>*:nth-child(n+3) { text-align:right }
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
:where(.report-data) .trait .locator>i { background:linear-gradient(100deg,#548bd5,light-dark(#77bfba,#233d3a) 38%,light-dark(#e8b574,#45362c) 62%,#ca8cc6) }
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
:where(.report-data) .legend { color:var(--muted); font-size:0.704rem; gap:6px 18px }
:where(.report-data) .legend span:first-child { margin-right:auto; color:var(--ink); font-weight:600 }
:where(.report-data) .legend i { width:10px; height:10px; margin-right:6px; border-radius:3px; display:inline-block }
:where(.report-data) .chart { display:grid; grid-template-columns:repeat(30,minmax(0,1fr)); align-items:stretch; gap:5px;
  height:175px; border-bottom:1px solid light-dark(#afc4dc,#414451); margin:18px 16px 34px 2px;
  background:repeating-linear-gradient(0deg,light-dark(#deebf6,#293b56) 0 1px,transparent 1px 25%) }
:where(.report-data) .chart>* { position:relative }
:where(.report-data) .chart a { display:flex; flex-direction:column-reverse }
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
  :where(.report-data) td,:where(.report-data) th { font-size:0.64rem; padding:8px 3px }
  :where(.report-data) thead th { font-size:0.616rem }
  :where(.report-data) .dot { width:8px; height:8px; margin-right:4px }
  :where(.report-data) .bands>div { grid-template-columns:3.2rem minmax(22px,1fr) minmax(2.4rem,auto) 2.8rem; gap:6px; font-size:0.656rem }
  :where(.report-data) .trait-tabs { gap:3px }
  :where(.report-data) .trait-tabs label { padding:10px 2px; font-size:0.672rem; flex:1 0 auto }
  :where(.report-data) .trait-content { width:100% }
  :where(.report-data) .traits>div { grid-template-columns:minmax(62px,1fr) minmax(48px,.8fr) minmax(60px,1fr) minmax(56px,1fr);
    font-size:0.672rem; padding:8px 0; gap:3px }
  :where(.report-data) .trait small { font-size:0.584rem }
  :where(.report-data) .trait>span:nth-child(3) { grid-template-columns:1fr; gap:3px }
  :where(.report-data) .trait>span:nth-child(3) .locator { order:2; height:5px }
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
  :where(.report-data) .bands>div { grid-template-columns:2.8rem minmax(14px,1fr) minmax(1.6rem,auto) 2.56rem; font-size:0.624rem }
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
:where(.report-data) .breakdown:has(td.large-n) { grid-template-columns:1fr }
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
}
@media(max-width:760px) {
  :where(.report-data) .large-traits>.trait-head { display:none }
  :where(.report-data) .large-traits>.trait { grid-template-columns:minmax(90px,1.15fr) 1fr 1fr; gap:6px; padding-block:11px;
    text-align:left; align-items:start; font-size:0.664rem }
  :where(.report-data) .large-traits>.trait span:first-child { grid-column:1/-1 }
  :where(.report-data) .large-traits>.trait span small { display:inline; margin-left:9px }
  :where(.report-data) .large-traits>.trait>span:nth-child(3) { grid-template-columns:1fr; gap:0 }
  :where(.report-data) .large-traits>.trait>span:nth-child(3) .locator { order:2; height:5px }
  :where(.report-data) .large-traits [data-head]::before { display:block; content:attr(data-head); font-size:0.6rem; color:var(--muted) }
  :where(.report-data) .large-traits .suppressed { grid-column:1/-1 }
  :where(.report-data) .lookup { align-items:flex-end }
}

:where(.report-data) .compare,:where(.report-data) .tiers>div,:where(.report-data) .level { display:flex; align-items:center; flex-wrap:wrap; gap:6px 12px }
:where(.report-data) .compare { justify-content:space-between; font-size:0.768rem; color:light-dark(#354f6d,#9fc4fd); padding:0 4px }
:where(.report-data) .tiers,:where(.report-data) .heat,:where(.report-data) .heat .row { display:grid; gap:8px; margin:16px 0 }
:where(.report-data) .tiers { grid-template-columns:repeat(5,minmax(0,1fr)); margin-bottom:0 }
:where(.report-data) .tiers>div { justify-content:space-between; background:light-dark(#f3f8fd,#212229); border:1px solid light-dark(#dceaf7,#414451); border-radius:14px; padding:15px; font-size:0.752rem }
:where(.report-data) .tiers .locator { width:100%; height:7px }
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
  :where(.report-data) .tiers .locator { grid-row:1; grid-column:2 }
  :where(.report-data) .tiers>div span:last-child { min-width:5.6rem; text-align:right }
}
@media(max-width:595px) {
  :where(.report-data) .tiers>div { gap:4px 8px; grid-template-columns:1fr auto; padding:8px 12px }
  :where(.report-data) .tiers>div span { text-align:right }
  :where(.report-data) .tiers .locator { grid-row:2; grid-column:1 }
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
:where(.report-data) .pair-entry .locator { height:13px }
:where(.report-data) .pair-entry small { margin:5px 0 }
:where(.report-data) .focus-title { gap:15px; flex-wrap:nowrap; margin-top:14px }
:where(.report-data) .focus-title .note { margin-top:3px }
:where(.report-data) .focus-title :is(img,.guide-pet) { border-radius:16px; background-color:light-dark(#edf6ff,#212229) }
:where(.report-data) .focus-breakdown article>div { margin-top:12px; padding-top:6px; display:grid;
  grid-template-columns:minmax(0,1fr) auto; gap:2px 6px; align-items:center }
:where(.report-data) .focus-breakdown article>div>span:first-child { font-size:0.752rem }
:where(.report-data) .focus-breakdown article strong { font-size:0.904rem; color:light-dark(#185492,#9fc4fd) }
:where(.report-data) .focus-breakdown article>div:nth-of-type(2) strong { color:light-dark(#725581,#c2adfc) }
:where(.report-data) .focus-breakdown .locator { display:block; height:9px; margin:5px 0 }
:where(.report-data) .focus-breakdown small,:where(.report-data) .focus-breakdown .locator { grid-column:1/-1 }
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
@media (prefers-reduced-motion:no-preference) {
  ::view-transition-new(root) { animation:appear .24s both }
  ::view-transition-old(root) { animation:fade .16s reverse both }
  @keyframes fade { from { opacity:0 } }
  :where(.report-data) .metric,:where(.report-data) .tile,:where(.report-data) .brief a,:where(.report-data) .filters a,:where(.report-data) button,:where(.report-data) .action,:where(.report-data) .wave-strip a { transition:transform .18s,background-color .2s,box-shadow .2s }
  :where(.report-data) .metric :is(img,.guide-pet),:where(.report-data) .avatar :is(img,.guide-pet),:where(.report-data) .focus-title :is(img,.guide-pet) { transition:transform .24s }
  :where(.report-data) .metric:active,:where(.report-data) a.action:active,:where(.report-data) .filters a:active,:where(.report-data) button:active { transform:scale(.975) }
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

@keyframes orbit { from { transform:rotate(10deg) } to { transform:rotate(370deg) } }
@keyframes meteor {
  0%,65% { opacity:0; transform:translate3d(60px,-40px,0) rotate(-36deg) }
  70% { opacity:1 }
  85%,100% { opacity:0; transform:translate3d(-395px,291px,0) rotate(-36deg) }
}
@keyframes arrival { from { opacity:0; transform:translate3d(0,23px,0) scale(.975) } }
@keyframes wander { 0%,100% { transform:translateY(1px) rotate(0) } 48% { transform:translateY(-7px) rotate(-4deg) } }
@keyframes pop { 0% { transform:scale(.7); opacity:.1 } 68% { transform:scale(1.055) } }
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
    animation:shine 5s ease-in-out 2 }
  :where(.report-data) .modes a,:where(.report-data) .segment a,:where(.report-data) .filters button { transition:all .28s var(--ease) }
  :where(.report-data) .chart a:hover i { filter:saturate(1.4); translate:0 -3px }
  :where(.report-data) .chart i { transition:translate .2s,filter .2s }
  :where(.report-data) details[open]>:not(summary) { animation:arrival .42s var(--ease) }
  @supports (animation-timeline:view()) {
    :where(.report-data) .panel,:where(.report-data) .brief,:where(.report-data) .tile,:where(.report-data) .wave-strip { animation:fade-up linear backwards; animation-timeline:view(block);
      animation-range:entry 0% entry 16% }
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
:where(.report-data) .memory-study .locator { margin:0 }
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
:where(.report-data) .draw-lists .locator { height:9px; margin:0 }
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
:where(.report-data) .calendar tbody td { color:light-dark(#566d85,#9fc4fd) }
:where(.report-data) .calendar tbody tr:hover { background:light-dark(#f6f9ff,#212229) }
:where(.report-data) .calendar a { display:block; min-width:48px; font-weight:680; padding:8px; border-radius:8px; color:light-dark(#215aab,#9fc4fd);
  background:radial-gradient(circle at clamp(6px,var(--amount),100% - 6px) 82%,currentColor 2px,transparent 3px) }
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
.film-link .ico { fill:#fff; stroke:none; width:21px; height:21px; margin-left:2px }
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
  .cover-foot { animation-delay:.38s }
  .descend .ico { animation:wave 1.7s ease-in-out infinite }
  .film-link span { animation:cue 2.85s ease-out infinite; transition:background-color .3s }
  .film-link:hover span { background:#fff4 }
  .language[open]>div,.frames em { animation:dissolve .32s var(--ease) }
  .frames i,.utilities a,.utilities summary .ico:last-child {
    transition:transform .38s var(--ease),width .35s var(--ease),background-color .24s }
  .language[open] summary .ico:last-child { transform:rotate(180deg) }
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
@font-face { font-family:Journal; src:url("/assets/journal-v1.woff2") format("woff2"); font-weight:500 900; font-display:swap;
  unicode-range:U+3001-30FF,U+4E00-9FFF,U+FF0C }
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
/* Solitude only reserves a sidebar column at 1200px. */
@media(max-width:1199.98px) {
  #wide,#nav .utilities #reader-toggle { display:none }
}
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
/* Leave room for the recalled menu while cover fonts and chips settle. */
#post #view:is(.filters,.front-filters,.atlas) {scroll-margin-top:42px}
.front #view { padding-top:0; scroll-margin-top:64px }
#home_center { --current-theme:#847287; --current-theme-op:color-mix(in srgb,var(--current-theme) 14%,transparent);
  --current-theme-op-deep:color-mix(in srgb,var(--current-theme) 87%,transparent); line-height:2 }
.home-center-content { position:relative }
.home-center-item { position:relative; flex:1 0 20% }
.home-center-item-title a::after { content:""; position:absolute; inset:0 }
/* The journal stacks slides at every width. Only the current picture and
   its own headline may receive a tap, including without the motion script. */
.home-center-title,.home-center-banner-item { opacity:0; visibility:hidden }
.home-center-content.paging :is(.home-center-banner-item:not(.in-frame),.home-center-title:not(.in-frame) a) { pointer-events:none }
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
.home-center-indicators input:checked+label::before,.home-center-indicators label.in-frame::before { width:19px; background:#fff }
.home-center-indicators :checked+label .ico { fill:white }
.home-center-indicators label:last-child { margin-left:6px }
.home-center-banner-item { --home-center-theme:var(--picture-color); --home-center-theme-op-deep:var(--picture-color); z-index:var(--slide-order,auto) }
.home-center-banner-item .home-center-cover img { object-position:center 35% }
.home-center-title,.home-center-banner-item { transition:opacity .35s,visibility .35s }
.home-center-item-icon .ico { color:#898a93 }
.home-center-item .home-center-item-title a { text-overflow:ellipsis; display:block }
.home-center-content:has(#select-1:checked) .story-1,.home-center-content:has(#select-2:checked) .story-2,
.home-center-content:has(#select-3:checked) .story-3,.home-center-content:has(#select-4:checked) .story-4,
.home-center-content:has(#select-5:checked) .story-5 { visibility:visible; opacity:1; --slide-order:1 }
.home-center-content:has(#select-1:checked) .home-center-item.story-1,.home-center-content:has(#select-2:checked) .home-center-item.story-2,
.home-center-content:has(#select-3:checked) .home-center-item.story-3,.home-center-content:has(#select-4:checked) .home-center-item.story-4,
.home-center-content:has(#select-5:checked) .home-center-item.story-5 { background:#ffffff27 }
.home-center-content:not(.paging):has(#auto-focus:checked) .story-1,
.home-center-content.paging .in-frame { visibility:visible; opacity:1 }
@keyframes feature-show {
  0%,17.5% { opacity:1; visibility:visible }
  20%,97.5% { opacity:0; visibility:hidden }
  100% { opacity:1; visibility:visible }
}
@keyframes story-light { 0%,17.5%,100% { background:#ffffff27 } 20%,97.5% { background:#0000001f } }
@media(prefers-reduced-motion:no-preference) {
  #home_center .story-1 { --offset:0s }
  #home_center .story-2 { --offset:-24s }
  #home_center .story-3 { --offset:-18s }
  #home_center .story-4 { --offset:-12s }
  #home_center .story-5 { --offset:-6s }
  .home-center-content:not(.paging):has(#auto-focus:checked) :is(.home-center-banner-item,.home-center-title) { animation:feature-show 30s var(--offset) linear infinite }
  .home-center-content:not(.paging):has(#auto-focus:checked) .home-center-item { animation:story-light 30s var(--offset) linear infinite }
  .home-center-content:has(a:focus-visible) :is(.home-center-banner-item,.home-center-title,.home-center-item) { animation-play-state:paused!important }
}
@media(hover:hover) {
  .home-center-content:hover :is(.home-center-banner-item,.home-center-title,.home-center-item) { animation-play-state:paused!important }
}
@media(max-width:985px) {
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
  width:100%; height:auto; margin:22px auto; background:none; padding:0; inset:auto; opacity:1; transition:none }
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
#home .journal-log .calendar a { color:var(--efu-fontcolor); background:radial-gradient(circle at clamp(6px,var(--amount),100% - 6px) 82%,currentColor 2px,transparent 3px) }
#home .journal-log .calendar a:is(:hover,:focus-visible) {
  color:var(--accent-ink); background-color:var(--efu-card-bg);
  box-shadow:inset 0 0 0 2px var(--accent-ink)
}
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
  #body-wrap #post .report-data .filters .period { grid-template-columns:1fr 1.16fr 1.34fr 1fr }
  #body-wrap #post .report-data .filters .period a {
    padding-inline:3px;font-size:clamp(13px,3.8vw,15px);text-wrap:balance;min-height:42px
  }
  #body-wrap #post .report-data .filters .period:lang(ja) {grid-template-columns:1fr 1.28fr 1.42fr 1fr}
  #body-wrap #post .report-data .segment { min-width:0 }
}
#footer #st-footer { gap:24px; flex-wrap:wrap }
#footer #st-footer .footer-group .footer-item {
  color:var(--efu-fontcolor); line-height:1.65; max-width:100%; white-space:normal; overflow-wrap:anywhere
}
#footer #st-footer .footer-group { max-width:100% }
@media(min-width:1261px) {
  #footer #footer-bar .footer-bar-links { padding-inline-end:78px }
}
#footer-bar .footer-bar-links,#footer-bar .footer-bar-right { display:flex; flex-wrap:wrap; gap:8px 12px }
#footer-bar .footer-bar-link { margin:0; white-space:normal }
#footer #footer_deal a { cursor:pointer; display:flex; align-items:center; justify-content:center }
#footer #footer_mini_logo { border-radius:50%; background:var(--efu-card-bg); overflow:hidden }
#footer #footer_mini_logo img { width:100%; height:100%; object-fit:contain }
#footer .deal_link .ico { color:var(--efu-card-bg) }
@media(max-width:650px) {
  #footer #st-footer { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); padding:16px; gap:8px 12px; margin-bottom:1.5rem }
  #footer #st-footer .footer-group { min-width:0 }
  #footer #st-footer .footer-group .footer-item { display:flex; flex-wrap:wrap; align-items:center; min-height:44px; font-size:clamp(14px,3.65vw,16px); padding:6px; line-height:1.45 }
  #footer #st-footer .footer-group:last-child { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); grid-column:1/-1; column-gap:12px }
  #footer #st-footer .footer-group:last-child .footer-title { grid-column:1/-1 }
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
)css"
R"css(
/* Adventure journal | cover */
/* Overrides for the Solitude palette. Color labels use the reading color,
   while saturated fills stay dark enough for white type in both themes. */
html:root[data-theme] {
  --efu-theme:#3e5fbc; --efu-main:var(--efu-theme); --efu-theme-op:#516ddd18;
  --efu-theme-op-deep:#3d60bde6; --efu-theme-op-light:#4262ae0e; --efu-theme-none:#4262ae00;
  --efu-nav-hover-text:white; --efu-fontcolor:#222f49; --efu-secondtext:#53647d;
  --efu-background:#f2f6fd; --efu-card-bg:#fff; --efu-card-border:#dfe7f4; --efu-secondbg:#f0f5fc;
  --efu-blue:#375fae; --efu-lighttext:#3d60b0; --glass:#ffffffed; --lift:#223c7511;
  --ink-mix:13%; --mist-mix:7%; --card-shadow:0 6px 24px #344e7a09,0 2px 5px #19254f05
}
html:root[data-theme=dark] {
  --efu-theme:#90bdfe; --efu-main:#435ba5; --efu-theme-op:#96bdf522;
  --efu-theme-op-deep:#384e8ed9; --efu-theme-op-light:#99c3fb1a;
  --efu-fontcolor:#edf2ff; --efu-secondtext:#b7c4dd; --efu-background:#0e1525; --efu-card-bg:#192236;
  --efu-card-border:#2c3e58; --efu-secondbg:#202d44; --efu-blue:#a8caff; --efu-lighttext:#c1d6ff;
  --glass:#142138f5; --lift:#0003; --ink-mix:76%; --mist-mix:21%
}
@media(prefers-color-scheme:dark) {
  html:root[data-theme=auto] {
    --efu-theme:#90bdfe; --efu-main:#435ba5; --efu-theme-op:#96bdf522;
    --efu-theme-op-deep:#384e8ed9; --efu-theme-op-light:#99c3fb1a;
    --efu-fontcolor:#edf2ff; --efu-secondtext:#b7c4dd; --efu-background:#0e1525; --efu-card-bg:#192236;
    --efu-card-border:#2c3e58; --efu-secondbg:#202d44; --efu-blue:#a8caff; --efu-lighttext:#c1d6ff;
    --glass:#142138f5; --lift:#0003; --ink-mix:76%; --mist-mix:21%
  }
}
#body-wrap {
  --accent-ink:color-mix(in srgb,var(--efu-main),var(--efu-fontcolor) var(--ink-mix));
  --tint:color-mix(in srgb,var(--efu-main) var(--mist-mix),var(--efu-card-bg));
  --rule:1px solid var(--efu-card-border); --rounding:20px; --gutter:clamp(18px,2.1vw,32px);
  --link:var(--accent-ink); --accent:var(--efu-main); --line:var(--efu-card-border);
  --blue:var(--accent-ink); --ink:var(--efu-fontcolor); --muted:var(--efu-secondtext);
  --efu-theme:var(--accent-ink); --efu-theme-op:color-mix(in srgb,var(--efu-main) 11%,transparent);
  --efu-lighttext:var(--accent-ink); background:var(--efu-background)
}
#body-wrap.post #page-header.post-bg::before { content:none }
#body-wrap.post #page-header.post-bg,.archive-cover {
  grid-template-columns:minmax(0,1fr); justify-items:stretch;
  display:grid; align-items:center; width:100%; isolation:isolate; position:relative;
  height:auto; min-height:clamp(370px,47svh,560px); padding:92px 0 79px; margin:0;
  color:white; background:linear-gradient(125deg,#172d55,color-mix(in srgb,var(--efu-main),#72b2e8 37%) 70%,#9faedc);
  overflow:visible; border-radius:0; z-index:2
}
/* The fixed nav belongs to this stacking context, above the side column. */
#body-wrap.post #page-header.post-bg { z-index:20 }
.front.second #page-header.not-top-img { position:absolute; inset:0 0 auto; height:61px; z-index:9; background:none }
.front.second #page-header #nav { background:none; box-shadow:none }
.front.second #page-header #nav :is(#site-name,.site-page,.utilities) { color:white }
.archive-cover { min-height:clamp(300px,39svh,450px); padding-block:90px 70px }
.archive-cover .chapter-art { background:var(--city,var(--winter)) center 35%/cover }
.chapter-art,.chapter-art .veil { position:absolute; inset:0; pointer-events:none; overflow:hidden }
.chapter-art { z-index:-1 }
#page-header .chapter-art #post-cover {
  display:block; position:absolute; inset:0; width:100%; height:100%; max-width:none; margin:0; object-fit:cover;
  object-position:58% 40%; border-radius:0; box-shadow:none
}
body:is(.wild,.hatch,.articles) #page-header .chapter-art #post-cover { object-position:58% 23%; scale:1.13; transform-origin:56% 22% }
body.memory #page-header .chapter-art #post-cover { object-position:55% 32% }
.chapter-art .veil { background:linear-gradient(180deg,#0a143a80,transparent 42%,#0b153c50 92%),
  linear-gradient(98deg,#0d1b3fce,#1b254f94 36%,#10234c16 86%) }
.chapter-copy {
  width:min(100%,1400px); padding:0 clamp(32px,5vw,82px); margin:0 auto; z-index:1;
  display:flex; flex-direction:column; align-items:flex-start; gap:20px; text-shadow:0 2px 12px #0c143766
}
#body-wrap .chapter-copy h1 {
  font-size:clamp(30px,3.1vw,48px); line-height:1.34; font-weight:700; max-width:23em;
  color:white; text-wrap:balance; padding:0; margin:0; letter-spacing:.025em; text-shadow:0 2px 16px #0a173c80
}
.chapter-copy :is(.crumbs,.chapter-meta),.chapter-copy :is(span,a) { display:inline-flex; align-items:center; gap:8px; flex-wrap:wrap }
.chapter-copy :is(.crumbs,.chapter-meta) { gap:14px; font-size:15px; line-height:1.35; color:white }
.chapter-copy .ico { width:17px; height:17px; flex:none }
.chapter-copy .crumbs>.ico { width:15px; opacity:.74 }
.chapter-copy .crumbs { font:700 16px/1.4 var(--round); letter-spacing:.045em }
#body-wrap .chapter-copy a { color:inherit; text-decoration:none; transition:background .25s,translate .25s }
#body-wrap .chapter-copy .to-story { padding:9px 15px; border:1px solid #ffffff6b; background:#17294a54; border-radius:27px;
  backdrop-filter:blur(12px); font-weight:600 }
#body-wrap .chapter-copy .to-story:hover { background:#20345eb3; translate:0 -2px }
.chapter-copy .crumbs a:hover { text-decoration:underline; text-underline-offset:.3em }
.tide { position:absolute; inset:auto 0 -1px; display:block; width:100%; height:clamp(34px,4vw,66px);
  color:var(--efu-background); overflow:hidden; z-index:1; pointer-events:none }
.tide i:nth-child(2) { translate:-25% 0 }
.front .cover-foot { bottom:max(8svh,68px) }
@media(max-width:760px) {
  #body-wrap { --gutter:16px; --rounding:16px }
  #body-wrap.post #page-header.post-bg,.archive-cover { min-height:345px; padding:101px 0 63px; align-items:end }
  .chapter-copy { padding:0 5.4vw; gap:16px }
  #body-wrap .chapter-copy h1 { font-size:clamp(25px,6.25vw,34px) }
  .chapter-art .veil { background:linear-gradient(180deg,#0e183c96,#18285227 28%,#101c44ac 69%,#111b3dce) }
  .chapter-copy :is(.crumbs,.chapter-meta) { gap:9px; font-size:14px }
  .chapter-copy .chapter-meta { row-gap:12px }
  .front .cover-foot { bottom:max(6svh,46px) }
}
@media(prefers-reduced-motion:no-preference) {
  @keyframes tidal { to { translate:-50% 0 } }
  @keyframes zoom-cover { 0% { transform:scale(1.065) } 100% { transform:scale(1) } }
  @keyframes chapter-in { from { opacity:0; translate:0 16px; filter:blur(4px) } }
  .chapter-art #post-cover { animation:zoom-cover 14s cubic-bezier(.1,.6,.25,1) both }
  .chapter-copy>* { animation:chapter-in .72s var(--ease) both }
  .chapter-copy h1 { animation-delay:.09s }
  .chapter-copy .chapter-meta { animation-delay:.18s }
  .chapter-copy .to-story .ico { animation:wave 2s ease-in-out infinite }
  .tide i { animation:tidal 17s linear infinite }
  .tide i:nth-child(2) { animation:tidal 12s linear infinite reverse; translate:0 }
  .tide i:last-child { animation-duration:24s }
}
)css"
R"css(
/* Adventure journal | navigation */
#page-header #nav #menus .menus_items { height:auto; gap:3px; align-items:center }
#page-header #nav #menus .menus_item { height:auto; padding:0; margin:0 }
#page-header #nav #menus .site-page {
  height:40px; display:inline-flex; align-items:center; justify-content:center; font-size:16px;
  padding:7px 14px; line-height:1.2; border-radius:34px; gap:6px; transition:background .24s,translate .24s
}
#page-header #nav #menus .site-page span { padding:0; margin:0 }
#page-header #nav #menus .site-page .ico { width:17px; height:17px; flex:none }
#page-header #nav #menus .site-page:is([aria-current],:hover) { background:#ffffff30; backdrop-filter:blur(9px);
  color:white; box-shadow:inset 0 0 0 1px #ffffff40; text-decoration:none }
#page-header #nav #menus .site-page:hover { translate:0 -2px }
#page-header #nav #menus .site-page:before { display:none }
#page-header #nav #nav-right .language>div { min-width:155px; border:var(--rule); background:var(--glass);
  border-radius:16px; backdrop-filter:blur(15px); box-shadow:0 12px 54px #08153632 }
#page-header #nav #nav-right .language>div a { color:var(--efu-fontcolor); border-radius:9px; text-shadow:none; text-decoration:none }
#page-header #nav #nav-right .language>div a:is([aria-current],:hover) { color:var(--accent-ink); background:var(--tint) }
#nav .menu-shade { display:none }
#page-header #nav #nav-group { position:relative; max-width:1480px; margin:auto; width:100% }
@media(max-width:1240px) {
  #page-header #nav #menus .site-page { padding-inline:11px; font-size:15px }
  #page-header #nav #menus .site-page .ico { display:none }
  #page-header #nav #nav-group { padding-inline:12px }
}
@media(max-width:985px) {
  #page-header #nav #nav-toggle:checked~#menus {
    display:block!important; height:auto; min-height:0; bottom:auto; right:auto; top:61px; left:12px;
    width:calc(100% - 24px); max-height:calc(100svh - 74px); overflow:auto; padding:10px;
    background:var(--glass); backdrop-filter:blur(20px); border:var(--rule); border-radius:18px; z-index:4;
    box-shadow:0 16px 60px #0d1a3c33; translate:none
  }
  #page-header #nav #nav-group:has(.language[open]) #nav-toggle:checked~#menus { top:218px; max-height:calc(100svh - 226px) }
  #page-header #nav #nav-toggle:checked~.menu-shade {
    position:absolute; display:block; z-index:2; inset:60px 0 auto; height:calc(100svh - 60px); background:#08163835; cursor:pointer
  }
  #page-header #nav #nav-toggle:checked~#nav-right label[for=nav-toggle] { background:var(--efu-main); color:#fff }
  #page-header #nav #menus .menus_items {
    position:static; height:auto; padding:0; width:100%; margin:0; gap:7px; grid-auto-rows:auto; align-items:stretch
  }
  #page-header #nav #menus .menus_items .menus_item {
    position:static; height:auto; min-height:0; min-width:0; width:auto; margin:0; padding:0; flex:none
  }
  #page-header #nav #menus .menus_item a.site-page {
    position:static; width:100%; max-width:none; height:51px; border-radius:11px; opacity:1;
    font:700 15px/1.35 var(--round); background:none; gap:7px; translate:0
  }
  #page-header #nav #menus .menus_item a.site-page .ico { display:block; color:var(--accent-ink); width:19px; height:19px }
  #page-header #nav #menus .menus_item a.site-page:hover { background:var(--tint); color:var(--accent-ink)!important }
  #page-header #nav #menus .menus_item a.site-page[aria-current] { background:var(--efu-main); color:#fff!important }
  #page-header #nav #menus .site-page[aria-current] .ico { color:#fff!important }
}
@media(max-width:520px) {
  #page-header #nav #menus .menus_item a.site-page { flex-direction:column; height:69px; gap:6px; font-size:14px }
  #page-header #nav #menus .menus_item a.site-page .ico { width:21px; height:21px }
}
)css"
R"css(
/* Adventure journal | highlights */
#body-wrap #home_top,.front #view { position:relative }
#body-wrap #home_top { padding-top:clamp(10px,1.55vw,25px); margin-top:0 }
.front.second #view { height:14px }
#home_center .home-center-content {
  --list:clamp(258px,28%,385px); position:relative; border-radius:var(--rounding); isolation:isolate;
  height:clamp(385px,30vw,445px); border:0; box-shadow:0 12px 38px #18295116; background:var(--efu-secondbg)
}
#home_center .home-center-left { width:100%; flex:1 }
#home_center .home-center-right {
  position:absolute; right:15px; top:15px; border-radius:16px; width:var(--list); height:calc(100% - 30px);
  padding:5px; background:linear-gradient(155deg,#10182c64,#0b1735a8); backdrop-filter:blur(24px) saturate(1.25);
  border:1px solid #ffffff38; z-index:15; box-shadow:0 5px 23px #15183920
}
#home_center .home-center-right .home-center-item {
  gap:12px; background:none; border-radius:11px; padding:9px 12px; min-height:0; margin:0
}
#home_center .home-center-item .home-center-item-icon { width:57px; height:43px; border-radius:8px; background:none; flex:none }
#home_center .home-center-item-icon img { object-fit:cover; max-width:none; width:100%; height:100%; border-radius:0; margin:0 }
#home_center .home-center-right .home-center-item-title a {
  display:-webkit-box; -webkit-line-clamp:2; -webkit-box-orient:vertical; overflow:hidden;
  white-space:normal; text-overflow:ellipsis; line-height:1.48; font:600 15px/1.45 var(--book);
  text-shadow:0 1px 5px #10244360; color:white; opacity:1; padding:0; margin:0
}
#home_center .home-center-right .home-center-item:is(:hover,:focus-within) {
  background:#ffffff33!important; box-shadow:inset 0 0 0 1px #fff4; translate:-2px 0
}
#home_center .home-center-right .home-center-item:hover img { scale:1.09 }
#home_center .home-center-content.paging .home-center-item.in-frame,
#home_center .home-center-content:has(#select-1:checked) .home-center-item.story-1,
#home_center .home-center-content:has(#select-2:checked) .home-center-item.story-2,
#home_center .home-center-content:has(#select-3:checked) .home-center-item.story-3,
#home_center .home-center-content:has(#select-4:checked) .home-center-item.story-4,
#home_center .home-center-content:has(#select-5:checked) .home-center-item.story-5 { background:#ffffff36; box-shadow:inset 0 0 0 1px #ffffff26 }
#home_center .home-center-mask { height:85%; background:linear-gradient(0deg,#06132bf2,transparent 80%),linear-gradient(50deg,#12274575,transparent 67%) }
#home_center .home-center-title { bottom:32px; width:calc(100% - var(--list) - 95px); max-width:none; line-height:1.45 }
#home_center .home-center-title .home-center-title-link {
  display:-webkit-box; -webkit-line-clamp:3; -webkit-box-orient:vertical;
  white-space:normal; font:700 clamp(23px,2.1vw,32px)/1.42 var(--round); text-shadow:0 2px 13px #02091bb3;
  max-width:100%; color:white; text-wrap:pretty; padding:0; margin:0 0 10px
}
#home_center .home-center-title-tag { font-size:14px; opacity:1; letter-spacing:.05em }
#home_center .home-center-indicators { right:calc(var(--list) + 38px); bottom:25px; gap:7px }
#home_center .home-center-indicators label { min-width:24px; min-height:32px }
#home_center .home-center-banner-item img { object-position:36% 43%; transition:scale 4s var(--ease) }
#home_center .home-center-banner-item:not(:first-child) img { object-position:45% 31% }
#home_center .home-center-banner-item:is(.story-2,.story-3) img[src*="world-note"] { scale:1.15; transform-origin:50% 25% }
#body-wrap #content-inner .home-category-bar { padding-block:9px; height:auto; margin-block:10px; background:none }
#category-bar .category-bar-items.home { align-items:center; gap:8px }
#category-bar .category-bar-item { margin-right:0 }
#category-bar .category-bar-item a { font-weight:600; border-radius:23px; border:var(--rule); text-decoration:none }
#category-bar .category-bar-item.select a,#category-bar .category-bar-item:hover a { color:white; background:var(--efu-main); border-color:transparent }
#home #recent-posts .recent-post-item { border-radius:var(--rounding); border:var(--rule); box-shadow:var(--card-shadow) }
#home .recent-post-item .recent-post-info { padding:21px 24px; height:auto; min-height:147px; gap:18px }
#home .recent-post-info-top-tips { display:flex; align-items:center; gap:10px; font:600 13px/1.6 var(--book); color:var(--accent-ink) }
#home .recent-post-item .article-title { line-height:1.45; margin:.2em 0 0; letter-spacing:.018em }
#home #recent-posts .recent-post-item:hover { box-shadow:0 12px 38px #122e5617; border-color:color-mix(in srgb,var(--efu-main) 45%,transparent) }
#body-wrap #aside-content .card-info { position:relative; border:0; border-radius:var(--rounding); background:none; overflow:hidden }
#body-wrap #aside-content .card-info .card-content {
  background:linear-gradient(170deg,#1528544d,#17235023 45%,#0b1a38df),var(--lake,var(--winter)) 61% 23%/auto 148% no-repeat,
    radial-gradient(ellipse at 15% 2%,#81b0b4,#5b6c9c 55%,#253563); color:white
}
#aside-content .card-info .card-content #sayhi { background:#11295257; backdrop-filter:blur(9px);
  border:1px solid #fff5; font-weight:600; color:white; font-size:14px }
#body-wrap #aside-content .card-info .card-content .avatar :is(img,.guide-pet) {
  border-radius:50%; background:#fffffff0; box-shadow:0 6px 28px #08173844; margin:0; object-fit:contain; border:4px solid #ffffff72
}
#body-wrap #aside-content .card-info .card-content .avatar .guide-pet img { box-shadow:none; background:none; border:none }
#aside-content .card-info .card-content .bottom-group { text-shadow:0 2px 5px #172243c4 }
#aside-content .card-info .card-content .bottom-group .desc { opacity:1 }
#body-wrap #aside-content .card-widget { border-radius:var(--rounding); box-shadow:var(--card-shadow) }
#body-wrap #aside-content .card-info .description { background:#101f3b94; backdrop-filter:blur(16px); border-radius:16px; padding:14px; color:white }
@media(max-width:1020px) {
  #home_center .home-center-right .home-center-item-title a { font-size:14px }
  #home_center .home-center-item .home-center-item-icon { width:45px; height:41px }
}
@media(max-width:820px) {
  #home_center .home-center-content { --list:0px; height:clamp(265px,60vw,350px) }
  #home_center .home-center-content .home-center-right { display:none }
  #home_center .home-center-mask {
    background:linear-gradient(to top,#06142eef,#081a35ba 32%,#0819377d 59%,transparent 88%);
    mask-image:none; backdrop-filter:none
  }
  #home_center .home-center-title { left:19px; bottom:50px; width:calc(100% - 36px) }
  #home_center .home-center-title .home-center-title-link { font-size:clamp(19px,4.4vw,24px); margin-bottom:6px }
  #home_center .home-center-indicators { left:12px; bottom:5px; right:auto; gap:2px }
  #home_center .home-center-indicators label { min-width:clamp(36px,11vw,44px); min-height:44px }
  #home .recent-post-item .recent-post-info { padding:18px; min-height:0; gap:12px }
  #body-wrap #content-inner .home-category-bar { margin-block:6px; padding-block:6px }
}
@media(prefers-reduced-motion:no-preference) {
  #home_center .home-center-banner:hover img { scale:1.065 }
  #home_center .home-center-item-icon img { transition:scale .35s }
  #home .recent-post-item:hover { translate:0 -4px }
  #body-wrap #aside-content .card-info .card-content .avatar { animation:hover-pet 6s ease-in-out infinite }
  @keyframes hover-pet { 0%,100% { translate:0 -2px } 50% { translate:0 6px } }
}
)css"
R"css(
/* Adventure journal | reader */
/* One reading column, with a byline and full-width chapter breaks. */
#body-wrap #content-inner #post {
  padding:var(--gutter); border-radius:var(--rounding); background:var(--efu-card-bg);
  border:var(--rule); box-shadow:var(--card-shadow); container-type:inline-size
}
#post .article-container .report-data { line-height:1.8; font-size:16px; gap:22px }
#post .article-container .report-data :is(h1,h2,h3,h4,summary) { font-family:var(--round); text-wrap:pretty }
#body-wrap #post .report-data :is(b,strong) { color:var(--efu-fontcolor); font-weight:650 }
#body-wrap #post .report-data :is(p,li,dt,dd) { text-align:start; overflow-wrap:anywhere }
#body-wrap #post .report-data :is(ul,ol) { padding:0; margin:0; list-style:none }
#body-wrap #post .report-data li::before { content:none }
#body-wrap #post .report-data li { margin:0 }
#body-wrap #post .report-data p { margin:0; line-height:1.85 }
#body-wrap #post .report-data img { padding:0; margin:0; box-shadow:none }
#body-wrap #post .report-data .panel,#body-wrap #post .report-data>:is(.related,.bulletin,.cinema,.resources) {
  position:relative; background:none; border:0; padding:clamp(25px,2.4vw,38px) 0 0;
  border-top:var(--rule); margin:0; min-width:0; scroll-margin-top:0
}
#body-wrap #post .report-data :is(.panel-title,.press-heading) {
  display:flex; align-items:baseline; justify-content:space-between; flex-wrap:wrap; gap:6px 15px; margin:0 0 18px; padding:0;
  line-height:1.5; min-width:0
}
#body-wrap #post .report-data :is(.panel-title,.press-heading,.resources,.about,.related,.cinema,.scope) h2,
#body-wrap .extras :is(.press-heading,.editor-note) h2 {
  display:flex; align-items:center; position:relative; gap:.52em; text-align:left; color:var(--efu-fontcolor);
  font:700 clamp(20px,1.53vw,25px)/1.5 var(--round); letter-spacing:.015em; padding:0; margin:0;
  overflow-wrap:anywhere; text-wrap:pretty
}
#body-wrap #post .report-data :is(.panel-title,.press-heading,.resources,.about,.related,.cinema) h2::before,
#body-wrap .extras :is(.press-heading,.editor-note) h2::before {
  display:block; position:static; content:""; width:.86em; height:.86em; top:auto; flex:none;
  clip-path:polygon(50% 0,64% 35%,100% 50%,64% 65%,50% 100%,36% 65%,0 50%,36% 35%);
  background:linear-gradient(120deg,var(--accent-ink) 35%,#92bcf0); transform:none; border:0; margin:0
}
#body-wrap #post .report-data .panel-title>span { color:var(--efu-secondtext); font-size:14px; line-height:1.7; text-align:left; white-space:normal }
#body-wrap #post .report-data .control-sheet { display:grid; gap:17px; min-width:0; grid-template-columns:minmax(0,1fr) }
#body-wrap #post .report-data .control-sheet :is(#view,.front-filters) { margin:0; padding:0; gap:14px 22px; min-width:0 }
#body-wrap #post .report-data .segment { gap:6px; flex-wrap:wrap }
#body-wrap #post .report-data :is(.segment,.modes) a,
#body-wrap #post .report-data .press-tabs label {
  text-decoration:none; padding:7px 14px; line-height:1.5; font-weight:560; font-size:15px; border:0;
  color:var(--efu-secondtext); background:var(--efu-secondbg); border-radius:24px; min-height:38px;
  display:inline-flex; justify-content:center; align-items:center; gap:5px; overflow-wrap:anywhere; white-space:normal
}
#body-wrap #post .report-data .segment.source { padding-top:16px; width:100%; border-top:1px dashed var(--efu-card-border); align-items:center }
#body-wrap #post .report-data :is(.segment,.modes) a:is([aria-current],:hover),
#body-wrap #post .report-data .press-tabs input:checked+label {
  background:var(--efu-main); color:white; box-shadow:0 3px 9px color-mix(in srgb,var(--efu-main) 18%,transparent)
}
#body-wrap #post .report-data :is(a,summary,button,select) { text-decoration-thickness:1px; cursor:pointer }
#body-wrap #post .report-data :is(.text-link,details summary,.press-heading a,.grade-link a,.channels a,.study-jump a,.resources a) {
  color:var(--accent-ink); line-height:1.6; font-weight:600; text-underline-offset:5px; font-size:15px
}
#body-wrap #post .report-data :is(a.action,button,.pager a[aria-current]) {
  display:inline-flex; align-items:center; justify-content:center; gap:7px; color:white; background:var(--efu-main);
  border-radius:22px; border:1px solid transparent; padding:8px 18px; min-height:42px;
  font:700 15px/1.5 var(--round); text-decoration:none; max-width:100%; white-space:normal
}
#body-wrap #post .report-data :is(a.action,button):hover {
  color:white; filter:brightness(.90); box-shadow:0 5px 19px color-mix(in srgb,var(--efu-main) 24%,transparent); translate:0 -1px
}
#body-wrap #post .report-data :is(input:not([type=radio],[type=checkbox]),select) {
  color:var(--efu-fontcolor); background:var(--efu-card-bg); border:1px solid color-mix(in srgb,var(--efu-card-border),var(--efu-secondtext) 24%);
  border-radius:12px; padding:7px 10px; min-height:42px; max-width:100%; font-size:15px; font-family:var(--book); font-weight:500
}
#body-wrap #post .report-data :is(input,select):focus-visible { outline:2px solid var(--accent-ink); outline-offset:2px }
#body-wrap #post .report-data form { flex-wrap:wrap; align-items:center; gap:9px; min-width:0 }
#body-wrap #post .report-data :is(form label,.note,.context,.range,.front-filters p) { color:var(--efu-secondtext); font-size:15px; line-height:1.7 }
#body-wrap #post .report-data .scope { margin:0; align-items:center; border-top:var(--rule); padding-top:21px; gap:10px }
#body-wrap #post .report-data .scope .region { background:var(--tint); color:var(--accent-ink); font-weight:600; padding:4px 12px }
#body-wrap #post .report-data .scope .region::before { background:var(--accent-ink) }
#body-wrap #post .report-data .empty {
  display:flex; align-items:center; justify-content:flex-start; flex-wrap:nowrap; gap:17px; text-align:left;
  padding:16px 0; margin:0; background:none; border:0; min-height:auto; line-height:1.65; box-shadow:none
}
#body-wrap #post .report-data .empty>.ico { width:48px; height:48px; padding:12px; border-radius:50%; background:var(--tint); color:var(--accent-ink); flex:none }
#body-wrap #post .report-data .empty strong { display:block; text-align:left; color:var(--efu-fontcolor); font-size:17px; font-weight:650 }
#body-wrap #post .report-data .empty p { color:var(--efu-secondtext); font-size:15px; text-align:left }
#body-wrap #post .report-data .unlock {
  background:linear-gradient(117deg,var(--tint),transparent); border-left:3px solid var(--accent-ink); border-radius:3px 15px 15px 3px;
  padding:21px 22px; gap:18px; text-align:left; margin:10px 0
}
#body-wrap #post .unlock .action { margin-top:12px }
#body-wrap #post .report-data .unlock strong { font:700 19px/1.6 var(--round) }
#body-wrap #post .report-data .unlock p { font-size:15px; margin-top:3px; color:var(--efu-secondtext) }
#body-wrap #post .report-data .about h3 { color:var(--accent-ink); margin:21px 0 6px; font-size:18px; font-weight:650 }
#body-wrap #post .report-data .about p { font-size:16px; margin:12px 0; line-height:1.95; color:var(--efu-secondtext) }
#body-wrap #post .report-data .about { padding-bottom:8px }
#body-wrap .report-data :is(.related,.editor-note) h2 { margin-bottom:14px }
#aside-content #card-toc { padding:20px; --efu-main:var(--accent-ink) }
#aside-content #card-toc .item-headline { display:flex; align-items:center; font:700 18px/1.5 var(--round) }
#aside-content #card-toc .chapters { counter-reset:chapter; gap:1px; margin-top:7px }
#aside-content #card-toc .chapters a {
  display:flex; align-items:center; gap:14px; padding:6px 12px; line-height:1.6; font-size:15px;
  counter-increment:chapter; border-radius:10px; color:var(--efu-fontcolor); transform:none; text-decoration:none
}
#aside-content #card-toc .chapters a::before { content:counter(chapter,decimal-leading-zero); font:600 13px/1.6 var(--book);
  color:var(--efu-secondtext); opacity:.9; display:block }
#aside-content #card-toc .chapters a:hover { background:var(--tint); color:var(--accent-ink); translate:2px 0 }
#body-wrap #post .report-data .contents-mobile>summary {
  align-items:center; display:inline-flex; padding:6px 12px; color:var(--accent-ink); background:var(--tint);
  gap:7px; border-radius:24px; font:700 15px/1.65 var(--round); list-style:none
}
#body-wrap #post .report-data .contents-mobile>summary::after {
  content:""; width:7px; height:7px; border:solid currentColor; border-width:0 2px 2px 0; rotate:45deg; margin:0 2px 4px 6px
}
#body-wrap #post .report-data .contents-mobile[open]>summary::after { rotate:225deg; margin:3px 2px 0 6px }
#body-wrap #post .report-data .contents-mobile .chapters { display:flex; gap:4px; flex-wrap:wrap; margin:12px 0 0 }
#body-wrap #post .report-data .contents-mobile .chapters a { background:var(--efu-secondbg); padding:8px 12px; border-radius:9px; font-size:14px }
@media(max-width:768px) {
  #body-wrap #content-inner #post { padding:18px var(--gutter); border:0; box-shadow:none }
  #body-wrap #post .report-data :is(.segment,.modes) a { padding:7px 11px; min-height:38px; font-size:14px }
  #body-wrap #post .report-data .segment { gap:6px }
  #body-wrap #post .report-data .empty { padding:10px 0; gap:12px }
  #body-wrap #post .report-data .empty>.ico { width:38px; height:38px; padding:9px }
  #body-wrap #post .report-data .unlock { padding:16px }
  #body-wrap #post .report-data :is(input:not([type=radio]),select) { font-size:16px }
  #body-wrap #post .report-data :is(.panel-title,.press-heading) { align-items:start; margin-bottom:12px }
}
)css"
R"css(
/* Adventure journal | figures */
#body-wrap #post .report-data :is(.panel,.field-digest,.control-sheet,.breakdown) { font-variant-numeric:tabular-nums }
#body-wrap #post .field-digest { display:grid; gap:16px; grid-template-columns:minmax(0,1fr); padding:0 }
#body-wrap #post .report-data .overview {
  height:auto; display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); padding:0;
  background:none; border:0; gap:12px; position:relative; margin:0; border-radius:0
}
#body-wrap #post .report-data .metric {
  position:relative; margin:0; padding:15px 14px; border:0; text-decoration:none; border-radius:14px;
  display:flex; flex-direction:column; gap:4px; min-height:0; align-items:flex-start; justify-content:flex-start;
  --tint:color-mix(in srgb,var(--hue) 12%,var(--efu-card-bg));
  background:linear-gradient(144deg,var(--tint),transparent); isolation:isolate
}
#body-wrap #post .overview a.metric:hover { background:var(--tint) }
#body-wrap #post .metric img { position:absolute; top:39px; right:9px; width:44px; height:44px; margin:0; opacity:1;
  background:none; object-fit:contain; border-radius:0; z-index:-1; box-shadow:none }
#body-wrap #post .overview a.metric:hover img { transform:translateY(-4px) rotate(5deg) }
#body-wrap #post .metric h3 { font:650 15px/1.6 var(--round); color:var(--efu-fontcolor); margin:0 }
#body-wrap #post .overview .metric p { font:700 clamp(24px,2vw,30px)/1.5 var(--book); letter-spacing:-.02em;
  color:var(--accent-ink); margin:2px 0; font-variant-numeric:tabular-nums; overflow-wrap:anywhere }
#body-wrap #post .metric p small { font-size:13px; color:var(--efu-secondtext); padding-left:2px; letter-spacing:0 }
#body-wrap #post .overview .metric span:last-child { margin-top:auto; font-size:14px; color:var(--efu-secondtext) }
#body-wrap #post .overview .metric:has(img) p { padding-right:42px }
#body-wrap #post .overview.large .metric img { position:static; height:32px; width:32px }
#body-wrap #post .overview.large .metric p { padding-right:0 }
#body-wrap #post .report-data .brief { margin:0; gap:8px 18px; align-items:start; flex-wrap:wrap }
#body-wrap #post .report-data .brief a {
  flex:1 1 190px; border-left:2px solid var(--efu-card-border); border-radius:0; padding:4px 14px;
  font-size:15px; display:flex; align-items:center; gap:6px; text-decoration:none
}
#body-wrap #post .brief a :is(b,strong) { color:var(--accent-ink) }
#body-wrap #post .brief a span { color:var(--efu-secondtext); font-size:14px }
#body-wrap #post .brief a img { width:39px; height:39px }
#body-wrap #post .report-data .note { color:var(--efu-secondtext); font-size:15px; line-height:1.85; margin:12px 0 0 }
#body-wrap #post .catch-gap{margin:12px 0 4px;padding:14px 18px;border-left:3px solid #258b86;background:#458c990d;border-radius:0 14px 14px 0;font-size:14px;line-height:1.65}
#body-wrap #post .catch-gap h3{margin:0;font-size:16px}
#body-wrap #post .catch-gap p{margin:6px 0}
#body-wrap #post .gap-rows a{display:flex;flex-wrap:wrap;gap:3px 14px;justify-content:space-between;border-top:1px solid #7593aa35;padding:8px 0;font-variant-numeric:tabular-nums}
#body-wrap #post .catch-gap small{display:block;font-size:13px;opacity:.86}
#body-wrap #post .field-intro .map-days {display:block;box-sizing:border-box;width:100%;max-width:100%;min-width:0;padding:0}
#body-wrap #post .field-intro .map-days>div {display:block;max-width:100%;min-width:0;overflow:auto}
#body-wrap #post .field-intro .map-days table {display:table;width:100%;min-width:0;table-layout:fixed}
#body-wrap #post .field-intro .map-days :is(td,th) {width:auto;min-width:0;white-space:normal;overflow-wrap:anywhere;text-align:center;line-height:1.5}
#body-wrap #post .field-intro .map-days p {min-width:0;white-space:normal;max-width:100%;overflow-wrap:anywhere}
@media(max-width:600px){
 #body-wrap #post .field-intro .map-days :is(td,th){padding:8px 2px;font-size:12px}
 #body-wrap #post .field-intro .map-days :is(td,th):last-child{width:21%}
}
#body-wrap #post .field-digest .note { margin:0 }
#body-wrap #post .report-data .context { margin:0; gap:4px 13px }
#body-wrap #post .report-data .hour-plot {
  position:relative; background:none; border:none; padding:14px 0 0; margin:12px 0; min-width:0; box-shadow:none
}
#body-wrap #post .report-data .hour-key { margin:0; padding:0; gap:4px 15px; display:flex; align-items:baseline; flex-wrap:wrap; font-size:16px }
#body-wrap #post .report-data .hour-key span { font-size:14px; color:var(--efu-secondtext) }
#body-wrap #post .report-data .hour-key b { color:var(--accent-ink); font:650 16px/1.6 var(--book); text-align:left }
#body-wrap #post .report-data .hour-chart {
  --height:clamp(115px,17cqi,180px); position:relative; display:grid;
  grid-template-columns:repeat(24,minmax(0,1fr)); grid-template-rows:var(--height); gap:0;
  padding:0; margin:34px 0 48px; overflow:visible; color:var(--accent-ink); isolation:isolate;
  background:repeating-linear-gradient(to top,var(--efu-card-border) 0 1px,transparent 1px 25%)
}
#body-wrap #post .hour-chart>span { position:relative; display:block; min-width:0; height:100%; line-height:1; color:var(--accent-ink) }
#body-wrap #post .hour-chart i {
  position:absolute; left:50%; top:calc(var(--level) * 100% / 112); translate:-50% -50%; display:none;
  width:9px; height:9px; overflow:visible; border:2px solid currentColor; border-radius:50%; background:var(--efu-card-bg)
}
#body-wrap #post .hour-chart [data-point] i { display:block }
#body-wrap #post .hour-chart .peak i { width:13px; height:13px; color:#e57d34; background:#fff; box-shadow:0 0 0 5px #f7a34335 }
#body-wrap #post .hour-chart small { color:var(--efu-secondtext); position:absolute; top:calc(100% + 12px); left:50%; translate:-50% 0; margin:0; font:500 13px/1 var(--book) }
#body-wrap #post .hour-chart [data-point]:hover { z-index:4; cursor:crosshair; background:linear-gradient(90deg,transparent 48%,var(--efu-card-border) 48% 52%,transparent 52%) }
#body-wrap #post .hour-chart [data-point]:hover i { scale:1.3; background:currentColor }
#body-wrap #post .hour-chart [data-point]:is(:hover,.traced)::after {
  content:attr(data-point); position:absolute; top:calc(var(--level) * 100% / 112 - 14px); left:50%; translate:-50% -100%;
  width:max-content; white-space:nowrap; padding:8px 13px; border-radius:10px; background:var(--efu-fontcolor); color:var(--efu-card-bg);
  box-shadow:0 3px 16px #162a4e25; font:600 14px/1.4 var(--book); pointer-events:none
}
#body-wrap #post .hour-chart [data-point]:nth-child(-n+6):is(:hover,.traced)::after { left:0; translate:0 -100% }
#body-wrap #post .hour-chart [data-point]:nth-last-child(-n+5):is(:hover,.traced)::after { right:0; left:auto; translate:0 -100% }
#body-wrap #post .report-data :is(.draw-history,.hour-table) { gap:0; padding:0; margin-top:12px; border-radius:0; background:none }
#body-wrap #post .report-data :is(.draw-history,.hour-table) li {
  font:500 15px/1.7 var(--book); font-variant-numeric:tabular-nums; padding:12px 4px;
  background:none; border:none; border-bottom:var(--rule); align-items:center; min-width:0; color:var(--efu-fontcolor)
}
#body-wrap #post .report-data :is(.draw-history,.hour-table) li:hover { background:var(--tint) }
#body-wrap #post .draw-history li strong a { font-weight:600; color:var(--accent-ink) }
#body-wrap #post .report-data table { width:100%; border-collapse:separate; border-spacing:0; background:none; border:none; margin:0 }
#body-wrap #post .report-data table :is(th,td) {
  font-size:15px; border:none; background:none; color:var(--efu-fontcolor); padding:10px;
  line-height:1.6; vertical-align:middle; font-variant-numeric:tabular-nums
}
#body-wrap #post .report-data table tr { background:none; border:none }
#body-wrap #post .report-data table thead th { padding-block:9px; font-size:14px; font-weight:550; color:var(--efu-secondtext);
  border-bottom:1px solid var(--efu-card-border); white-space:normal; background:none }
#body-wrap #post .report-data table tbody tr+tr :is(th,td) { border-top:1px dashed var(--efu-card-border) }
#body-wrap #post .report-data table tbody tr:hover { background:var(--tint) }
#body-wrap #post .report-data table tbody :is(th,td) a { font-weight:600; color:var(--accent-ink); text-decoration:none }
#body-wrap #post .report-data .breakdown { display:grid; grid-template-columns:minmax(200px,31%) minmax(0,1fr); gap:clamp(15px,3vw,48px); align-items:center }
#body-wrap #post .breakdown .dot { display:inline-block; width:9px; height:9px; border-radius:50%; background:var(--color); margin-right:8px; vertical-align:middle }
#body-wrap #post .breakdown table tbody td:nth-child(3) { position:relative; padding-bottom:16px; font-weight:650 }
#body-wrap #post .report-data .frequency-guide { margin:0; border:0; background:none; padding:0; color:var(--efu-fontcolor) }
#body-wrap #post .report-data .frequency-guide>div { display:flex; flex-wrap:wrap; gap:12px 27px }
#body-wrap #post .report-data .frequency-guide>div>div { flex:1 1 235px; background:none; padding:4px 0 4px 16px;
  border:0; border-left:3px solid var(--efu-card-border); border-radius:0; font-size:15px; gap:2px 12px; color:var(--efu-secondtext) }
#body-wrap #post .report-data .frequency-guide :is(small,strong) { font-size:15px }
#body-wrap #post .report-data .frequency-guide b { color:var(--accent-ink) }
#body-wrap #post .report-data .frequency-guide details { margin-top:13px }
@container (max-width:815px) {
  #body-wrap #post .report-data .overview { grid-template-columns:repeat(2,minmax(0,1fr)) }
  #body-wrap #post .report-data .hour-chart small { font-size:12px }
}
@container (max-width:685px) {
  #body-wrap #post .report-data .breakdown { grid-template-columns:minmax(0,1fr); gap:15px; justify-items:center }
  #body-wrap #post .report-data .hour-chart small { display:none }
  #body-wrap #post .report-data .hour-chart>span:nth-of-type(3n+1) small { display:block }
  #body-wrap #post .hour-chart i { width:7px; height:7px }
  #body-wrap #post .hour-chart .peak i { width:9px; height:9px }
  #body-wrap #post .report-data .metric { padding:12px }
  #body-wrap #post .metric h3 { font-size:14px }
  #body-wrap #post .metric img { width:31px; height:31px; top:42px }
  #body-wrap #post .overview .metric:has(img) p { padding-right:21px }
  #body-wrap #post .overview .metric span:last-child { font-size:13px }
  #body-wrap #post .report-data table :is(th,td) { font-size:14px; padding:8px 4px }
}
@container(max-width:420px) {
  #body-wrap #post .report-data .breakdown tbody tr { border-bottom:var(--rule); padding:10px 0 }
  #body-wrap #post .breakdown table tbody tr :is(th,td) { border:0!important; padding:4px; line-height:1.4 }
  #body-wrap #post .breakdown table tbody td:nth-child(3)::after { bottom:-2px; left:4px }
  #body-wrap #post .overview .metric:has(img) p { padding-right:0 }
  #body-wrap #post .metric img { position:static; margin:6px 0 0 }
}
)css"
R"css(
/* Adventure journal | published days */
@property --unfold { syntax:"<number>"; inherits:true; initial-value:1 }
#body-wrap #post .report-data .replay {
  --lane:41px; --beat:4s; display:block; position:relative; margin:0 0 30px;
  border:0; padding:0; background:none; max-width:100%; min-width:0
}
#body-wrap #post .report-data .replay figcaption {
  display:flex; margin:0 0 18px; gap:5px 10px; padding:0; flex-wrap:wrap; align-items:center;
  line-height:1.6; text-align:left; color:var(--efu-secondtext); font-size:14px
}
#body-wrap #post .replay figcaption .ico { color:var(--accent-ink); width:21px }
#body-wrap #post .replay figcaption strong { font:700 18px/1.4 var(--round); margin-right:4px }
#body-wrap #post .replay .play-field { display:grid; grid-template-columns:minmax(0,1fr); isolation:isolate; position:relative; min-width:0 }
#body-wrap #post .replay .moment {
  display:grid; grid-template-columns:minmax(160px,24%) minmax(0,1fr); gap:25px; grid-area:1/1;
  align-items:center; visibility:hidden; opacity:0; min-width:0; color:var(--efu-fontcolor)
}
#body-wrap #post .replay .dateline {
  display:flex; flex-direction:column; align-items:flex-start; justify-content:center; gap:3px; padding:8px 0;
  line-height:1.36; font:600 17px/1.65 var(--book); border-right:1px solid var(--efu-card-border)
}
#body-wrap #post .replay .dateline time { color:var(--accent-ink); font:650 clamp(18px,2.5cqi,23px)/1.4 var(--round) }
#body-wrap #post .replay .dateline strong { font:700 clamp(21px,3.3cqi,32px)/1.36 var(--book); letter-spacing:-.03em; font-variant-numeric:tabular-nums }
#body-wrap #post .replay .dateline small { color:var(--efu-secondtext); font-size:14px; font-weight:500 }
.lanes { position:relative; min-width:0; height:calc(var(--rows) * var(--lane)) }
.lane {
  display:grid; grid-template-columns:6em minmax(0,1fr) minmax(6.5em,auto) 5em; align-items:center; line-height:1.3;
  position:absolute; width:100%; left:0; height:var(--lane); top:0; gap:10px; text-align:right; font-size:15px;
  transform:translateY(calc(100% * var(--pos)))
}
.lane span { font-family:var(--round); text-align:left; letter-spacing:.03em }
.lane span::before { content:""; display:inline-block; border-radius:50%; width:8px; height:8px; margin-right:7px; vertical-align:2px; background:var(--tone) }
.lane small { font-size:14px; color:var(--efu-secondtext); text-align:right }
.lane i,.report-data .locator {
  position:relative; display:block; width:100%; height:14px;
  background:radial-gradient(circle,currentColor .65px,transparent 1px) center/9px 3px repeat-x
}
.lane i::after,.report-data .locator>* {
  content:""; display:block; position:absolute; left:clamp(6px,var(--share),100% - 6px); top:50%; width:10px; height:10px;
  translate:-50% -50%; rotate:45deg; background:linear-gradient(135deg,#fff,var(--ink,var(--tone,var(--accent-ink))) 55%,#203e64);
  box-shadow:2px 2px 5px #19376647
}
.lane i::after { left:calc(var(--last) * (1 - var(--unfold)) + var(--share) * var(--unfold)) }
.replay .braid {
  display:grid; grid-template-columns:repeat(var(--days),minmax(0,1fr)); position:relative; isolation:isolate;
  height:clamp(165px,32cqi,310px); margin:10px 0 46px;
  background:linear-gradient(180deg,var(--efu-card-bg),transparent 30% 70%,var(--efu-card-bg)),
    linear-gradient(90deg,var(--efu-card-bg),transparent 38% 62%,var(--efu-card-bg))
}
.replay .braid::before { content:""; position:absolute; inset:0; z-index:-2; background:var(--chapter-image,var(--winter)) center 42%/cover;
  opacity:.17; mask-image:radial-gradient(ellipse at center,black 10%,transparent 72%) }
.braid label { position:relative; cursor:pointer; display:grid; justify-items:center; color:var(--efu-secondtext) }
.braid label span { position:absolute; top:calc(100% + 5px); font:550 clamp(10px,2.55cqi,14px)/1.5 var(--book); white-space:nowrap }
.braid label::before { content:""; position:absolute; inset:0; opacity:0; visibility:hidden;
  background:linear-gradient(90deg,transparent,var(--efu-theme-op),transparent);
  mask-image:linear-gradient(transparent,black 20% 80%,transparent) }
.braid label:hover span { color:var(--accent-ink) }
.braid label:hover { background:linear-gradient(90deg,transparent 49%,var(--efu-theme-op) 49% 51%,transparent) }
#body-wrap #post .replay .rank-key { color:var(--efu-secondtext); font:500 14px/1.6 var(--book); margin:8px 0 }
.replay:has(.lane:hover) .braid .thread { opacity:.19 }
#post .replay:has(.series-0:hover) .thread-0 { opacity:1 }
#post .replay #still-0:checked~.braid [for=still-0]::before { visibility:visible; opacity:1 }
#post .replay:has(.series-1:hover) .thread-1 { opacity:1 }
#post .replay #still-1:checked~.braid [for=still-1]::before { visibility:visible; opacity:1 }
#post .replay:has(.series-2:hover) .thread-2 { opacity:1 }
#post .replay #still-2:checked~.braid [for=still-2]::before { visibility:visible; opacity:1 }
#post .replay:has(.series-3:hover) .thread-3 { opacity:1 }
#post .replay #still-3:checked~.braid [for=still-3]::before { visibility:visible; opacity:1 }
#post .replay:has(.series-4:hover) .thread-4 { opacity:1 }
#post .replay #still-4:checked~.braid [for=still-4]::before { visibility:visible; opacity:1 }
#post .replay:has(.series-5:hover) .thread-5 { opacity:1 }
#post .replay #still-5:checked~.braid [for=still-5]::before { visibility:visible; opacity:1 }
#post .replay:has(.series-6:hover) .thread-6 { opacity:1 }
#post .replay #still-6:checked~.braid [for=still-6]::before { visibility:visible; opacity:1 }
@media(prefers-reduced-motion:no-preference) {
  .braid .thread { transition:opacity .28s }
}
.replay .filmstrip { display:flex; align-items:center; gap:6px; margin-top:16px; flex-wrap:wrap }
.replay .filmstrip label,#body-wrap #post .replay .filmstrip button {
  display:inline-flex; height:38px; justify-content:center; align-items:center; gap:6px; min-width:65px; padding:0 12px;
  border-radius:24px; font:600 14px/1.4 var(--book); flex:0 0 auto; cursor:pointer;
  color:var(--efu-secondtext); background:var(--efu-secondbg); text-align:center; white-space:nowrap; position:relative; overflow:hidden
}
.replay .filmstrip label[for=hold],#body-wrap #post .replay .filmstrip button { display:none }
.replay .filmstrip label:hover { color:var(--accent-ink); background:var(--tint) }
.replay .filmstrip button .ico { width:15px; height:15px; fill:currentColor }
.replay #hold:checked~.filmstrip label[for=hold] span:first-child,.replay #hold:not(:checked)~.filmstrip label[for=hold] span:last-child { display:none }
#body-wrap #post .replay #follow:checked~.filmstrip button { background:var(--efu-main); color:white }
.replay #follow:focus-visible~.filmstrip button,.replay #hold:focus-visible~.filmstrip label[for=hold] { outline:2px solid var(--accent-ink); outline-offset:2px }
#post .replay #still-0:checked~.play-field .date-0 { visibility:visible; opacity:1 }
#body-wrap #post .replay #still-0:checked~.filmstrip [for=still-0] { background:#395597; color:#fff }
#post .replay #still-0:focus-visible~.filmstrip [for=still-0] { outline:2px solid var(--accent-ink) }
#post .replay #still-1:checked~.play-field .date-1 { visibility:visible; opacity:1 }
#body-wrap #post .replay #still-1:checked~.filmstrip [for=still-1] { background:#395597; color:#fff }
#post .replay #still-1:focus-visible~.filmstrip [for=still-1] { outline:2px solid var(--accent-ink) }
#post .replay #still-2:checked~.play-field .date-2 { visibility:visible; opacity:1 }
#body-wrap #post .replay #still-2:checked~.filmstrip [for=still-2] { background:#395597; color:#fff }
#post .replay #still-2:focus-visible~.filmstrip [for=still-2] { outline:2px solid var(--accent-ink) }
#post .replay #still-3:checked~.play-field .date-3 { visibility:visible; opacity:1 }
#body-wrap #post .replay #still-3:checked~.filmstrip [for=still-3] { background:#395597; color:#fff }
#post .replay #still-3:focus-visible~.filmstrip [for=still-3] { outline:2px solid var(--accent-ink) }
#post .replay #still-4:checked~.play-field .date-4 { visibility:visible; opacity:1 }
#body-wrap #post .replay #still-4:checked~.filmstrip [for=still-4] { background:#395597; color:#fff }
#post .replay #still-4:focus-visible~.filmstrip [for=still-4] { outline:2px solid var(--accent-ink) }
#post .replay #still-5:checked~.play-field .date-5 { visibility:visible; opacity:1 }
#body-wrap #post .replay #still-5:checked~.filmstrip [for=still-5] { background:#395597; color:#fff }
#post .replay #still-5:focus-visible~.filmstrip [for=still-5] { outline:2px solid var(--accent-ink) }
#post .replay #still-6:checked~.play-field .date-6 { visibility:visible; opacity:1 }
#body-wrap #post .replay #still-6:checked~.filmstrip [for=still-6] { background:#395597; color:#fff }
#post .replay #still-6:focus-visible~.filmstrip [for=still-6] { outline:2px solid var(--accent-ink) }

@media(prefers-reduced-motion:no-preference) {
  @keyframes turn-2 {
  0% { opacity:1; visibility:visible; --unfold:0 }
  9.500% { opacity:1; visibility:visible; --unfold:1; animation-timing-function:step-end }
  50.000%,100% { opacity:0; visibility:hidden; --unfold:1 }
}
@keyframes turn-3 {
  0% { opacity:1; visibility:visible; --unfold:0 }
  6.333% { opacity:1; visibility:visible; --unfold:1; animation-timing-function:step-end }
  33.333%,100% { opacity:0; visibility:hidden; --unfold:1 }
}
@keyframes turn-4 {
  0% { opacity:1; visibility:visible; --unfold:0 }
  4.750% { opacity:1; visibility:visible; --unfold:1; animation-timing-function:step-end }
  25.000%,100% { opacity:0; visibility:hidden; --unfold:1 }
}
@keyframes turn-5 {
  0% { opacity:1; visibility:visible; --unfold:0 }
  3.800% { opacity:1; visibility:visible; --unfold:1; animation-timing-function:step-end }
  20.000%,100% { opacity:0; visibility:hidden; --unfold:1 }
}
@keyframes turn-6 {
  0% { opacity:1; visibility:visible; --unfold:0 }
  3.167% { opacity:1; visibility:visible; --unfold:1; animation-timing-function:step-end }
  16.667%,100% { opacity:0; visibility:hidden; --unfold:1 }
}
@keyframes turn-7 {
  0% { opacity:1; visibility:visible; --unfold:0 }
  2.714% { opacity:1; visibility:visible; --unfold:1; animation-timing-function:step-end }
  14.286%,100% { opacity:0; visibility:hidden; --unfold:1 }
}

  .replay:not(.paging) #follow:checked~.braid label::before,.replay:not(.paging) #follow:checked~.play-field .moment,
  .replay:not(.paging) #follow:checked~.filmstrip label[for^=still]::after {
    animation:var(--loop) calc(var(--beat) * var(--days)) ease-in-out calc(var(--beat) * (var(--slot) - var(--days))) infinite
  }
  #body-wrap #post .replay.paging .moment.in-frame,
  .replay.paging .braid label.in-frame::before { visibility:visible; opacity:1 }
  .replay.paging .filmstrip label:not(.in-frame)::after { visibility:hidden }
  .replay.paging .moment.in-frame .lane i::after { animation:locate-share calc(.19 * var(--beat)) ease-in-out }
  /* Keep the real projected contour fixed. Translate one soft reflection
     within it instead of repainting every gradient along the whole path. */
  .replay.paging .thread em.in-frame>span {
    --depth:5px; position:absolute; inset:0; z-index:1; clip-path:var(--edge); translate:0 -3px
  }
  .replay.paging .thread em.in-frame>span::before {
    content:""; position:absolute; inset:0;
    background:linear-gradient(90deg,transparent 8%,#fff1c47a 32%,#fffcec,#fff1c47a 68%,transparent 92%);
    animation:stream-light calc(.45 * var(--beat)) ease-in-out both
  }
  .replay.paging:has(#hold:checked) .lane i::after,.resting .lane i::after,
  .replay.paging:has(#hold:checked) .thread em>span::before,.resting .thread em>span::before {
    animation-play-state:paused!important
  }
  @keyframes stream-light { from { transform:translateX(-100%) } to { transform:translateX(100%) } }
  @keyframes locate-share { from { left:var(--last) } to { left:var(--share) } }
  @supports (translate:calc(1% / 100% * 100cqi)) {
    .replay.paging .lane i { container-type:inline-size }
    .replay.paging .moment.in-frame .lane i::after { animation-name:drift-share }
    @keyframes drift-share {
      from { translate:calc(-50% + (var(--last) - var(--share)) / 100% * 100cqi) -50% }
      to { translate:-50% -50% }
    }
  }
  .replay #follow:checked~.filmstrip label[for^=still]::after {
    content:""; position:absolute; inset:auto auto 0 0; height:3px; width:100%; border-radius:6px; background:var(--accent-ink)
  }
  .replay #follow:checked~.filmstrip label[for=hold],#body-wrap #post .replay .filmstrip button { display:inline-flex }
  .replay #follow:checked~#hold:checked~.filmstrip label[for^=still]::after,
  .replay #follow:checked~#hold:checked~.braid label::before,.replay #follow:checked~#hold:checked~.play-field .moment { animation-play-state:paused }
}
@media(prefers-reduced-motion:reduce) {
  #body-wrap .replay #follow,#body-wrap .replay #hold { display:none }
  #post .replay #follow:checked~.play-field .moment:last-child { opacity:1; visibility:visible }
  .replay #follow:checked~.filmstrip label:last-child { background:var(--efu-main); color:white }
}
@container(max-width:785px) {
  #body-wrap #post .replay .moment { grid-template-columns:minmax(0,1fr); gap:5px; align-content:start }
  #body-wrap #post .replay .dateline { flex-flow:row wrap; align-items:baseline; justify-content:flex-start; border:0; gap:6px 15px }
  #body-wrap #post .report-data .replay figcaption { margin-bottom:4px }
  .replay .lane { gap:6px; grid-template-columns:5.6em minmax(0,1fr) 6.3em 4.65em; font-size:14px }
  .replay .filmstrip { gap:6px }
  .replay .filmstrip label,#body-wrap #post .replay .filmstrip button { min-width:0; padding-inline:11px }
}
@container(max-width:420px) {
  .replay .lane { gap:4px; grid-template-columns:5.2em minmax(0,1fr) 4.8em 4.4em; font-size:13px }
  .replay .lane small { font-size:13px }
  .replay .lane span::before { width:6px; height:6px; margin-right:4px }
  .replay .lane i { height:10px }
}
)css"
R"css(
/* Adventure journal | atlas and results */
#body-wrap #post .report-data .banner-grid {
  display:grid; grid-template-columns:1fr; gap:0; padding:0; margin:18px 0 0; max-width:none; min-width:0
}
#body-wrap #post .report-data .banner-grid article {
  padding:16px 14px; position:relative; border-radius:0; border:0; border-top:var(--rule);
  box-shadow:none; background:none; color:var(--efu-fontcolor); display:grid; grid-template-columns:minmax(0,1fr) auto;
  gap:6px 20px; align-items:center; margin:0
}
#body-wrap #post .report-data .banner-grid article>a:first-child {
  display:grid; grid-template-columns:minmax(0,1.2fr) minmax(0,1fr); align-items:baseline; gap:4px 12px; grid-row:1/3;
  font:500 15px/1.65 var(--book); text-decoration:none; padding:0; color:var(--efu-fontcolor)
}
#body-wrap #post .banner-grid article a:first-child small { color:var(--efu-secondtext); font-size:14px }
#body-wrap #post .banner-grid article a:first-child strong {
  grid-area:2/1; color:var(--accent-ink); font:700 19px/1.52 var(--round); min-width:0; margin:0
}
#body-wrap #post .banner-grid strong+.text-link,#body-wrap #post .banner-grid .text-link { font-size:14px; padding:0; justify-self:start }
#body-wrap #post .banner-grid article>small { color:var(--efu-secondtext); font-size:14px }
#body-wrap #post .banner-grid article>a:first-child>span { font-size:15px; min-width:0; color:var(--efu-fontcolor) }
#body-wrap #post .report-data .banner-grid article:is(:hover,:focus-within,.chosen) { background:linear-gradient(110deg,var(--tint),transparent 95%) }
#body-wrap #post .banner-grid article>a:first-child:hover strong { text-decoration:underline; text-underline-offset:4px }
#body-wrap #post .report-data .memory-study .banner-grid article { display:block; padding:0 }
#body-wrap #post .report-data .memory-study .banner-grid article>a:first-child {
  display:grid; grid-template-columns:minmax(220px,1fr) minmax(240px,1.15fr);
  margin:0; padding:21px 0; column-gap:clamp(18px,4cqi,42px); row-gap:4px; align-items:center
}
#body-wrap #post .report-data .memory-study .banner-grid article>a:first-child>* { grid-column:1 }
#body-wrap #post .report-data .memory-study .banner-grid .memory-title {
  display:flex; align-items:center; gap:10px; padding-left:84px; position:relative; min-height:32px
}
#body-wrap #post .banner-grid .memory-title :is(.ico:first-child,img) {
  width:76px; height:76px; margin:0; border:0; position:absolute; left:0; top:0; object-fit:contain; border-radius:0;
  filter:drop-shadow(0 5px 7px #311b6628); background:transparent
}
#body-wrap #post .banner-grid .memory-title .ico:last-child { width:18px; height:18px; flex:none; color:var(--accent-ink) }
#body-wrap #post .banner-grid article:hover .memory-title img { transform:rotate(-9deg) scale(1.1) }
#body-wrap #post .banner-grid article:hover .memory-title .ico:last-child { translate:5px }
#body-wrap #post .memory-study article .memory-title~:is(span,small) { padding-left:84px; line-height:1.4 }
#body-wrap #post .memory-study article .memory-title~small { font-size:14px; color:var(--efu-secondtext) }
#body-wrap #post .memory-study article>a:first-child:not(:has(ul)) { min-height:119px }
#body-wrap #post .report-data .memory-study .banner-grid article>a:first-child>ul { grid-area:1/2/4/3 }
#body-wrap #post .report-data :is(.banner-grid,.draw-lists) li { display:grid; grid-template-columns:5.2em minmax(15px,1fr) 5.5em 4.7em;
  gap:6px; align-items:center; margin:0; padding:6px 0; font-size:15px; font-variant-numeric:tabular-nums }
#body-wrap #post .report-data .banner-grid li { grid-template-columns:2.2em minmax(15px,1fr) 5.3em 4.7em }
#body-wrap #post .report-data :is(.banner-grid,.draw-lists) li :is(b,small) { text-align:right; color:var(--efu-fontcolor); margin:0; font-size:14px }
#body-wrap #post .report-data :is(.banner-grid,.draw-lists) li>small { color:var(--efu-secondtext) }
#body-wrap #post .report-data :is(.banner-grid,.draw-lists) li:not(:has(.locator)) { grid-template-columns:1fr auto }
#body-wrap #post .report-data .draw-dates { padding:14px 0; margin:16px 0 0; border:0; border-top:var(--rule); line-height:1.6 }
#body-wrap #post .report-data .draw-metrics { margin:8px 0 26px; gap:13px; display:flex; flex-wrap:wrap }
#body-wrap #post .report-data .draw-metrics>div { display:grid; align-content:start; background:none; flex:1 1 145px; border:0; border-left:3px solid var(--tint);
  min-width:0; padding:3px 12px; border-radius:0; color:var(--efu-secondtext); font-size:15px }
#body-wrap #post .report-data .draw-metrics>div strong { color:var(--accent-ink); font:700 clamp(22px,3cqi,30px)/1.5 var(--book); margin:4px 0 }
#body-wrap #post .report-data .draw-metrics small { font-size:14px; color:var(--efu-secondtext) }
#body-wrap #post .draw-results .draw-lists { margin:18px 0; gap:14px 30px }
#body-wrap #post .report-data :is(.draw-lists,.draw-items) h3 { padding:0; margin:10px 0;
  font:700 18px/1.5 var(--round); color:var(--efu-fontcolor) }
#body-wrap #post .report-data :is(.draw-lists,.draw-items) h3::before { display:none }
#body-wrap #post .report-data .draw-atlas { display:grid; grid-template-columns:repeat(auto-fill,minmax(min(100%,243px),1fr)); gap:12px 16px }
#body-wrap #post .report-data .draw-atlas a { display:flex; align-items:center; gap:12px; padding:9px;
  border:0; text-decoration:none; box-shadow:none; background:none; border-radius:13px; min-width:0 }
#body-wrap #post .report-data .draw-atlas a:hover { background:var(--tint) }
#body-wrap #post .draw-atlas .draw-thumb { width:55px; height:55px; border-radius:16px; flex:none; background-color:var(--tint);
  background-size:cover; object-fit:contain; overflow:hidden }
#body-wrap #post .draw-atlas .draw-thumb img { object-fit:contain; height:100%; width:100%; background:none }
#body-wrap #post .draw-atlas a strong { font-size:16px; font-weight:650 }
#body-wrap #post .draw-atlas small { color:var(--efu-secondtext); font-variant-numeric:tabular-nums; font-size:14px }
#body-wrap #post .draw-atlas a b { margin-left:auto; font-weight:700; color:var(--accent-ink) }
#body-wrap #post .report-data .replay .dateline {
  background:linear-gradient(135deg,#111e37c4,#0c193977),var(--chapter-image,var(--winter)) 60% 25%/cover;
  border:0; border-radius:17px; color:white; gap:8px; padding:20px; align-self:stretch;
  line-height:1.35; text-shadow:0 2px 8px #0d13367d
}
#body-wrap #post .report-data .replay .dateline :is(time,strong,small) { color:white }
#body-wrap #post .report-data .replay .dateline strong { overflow-wrap:anywhere; letter-spacing:-.04em }
#body-wrap #post .report-data .replay .dateline time { font-size:clamp(17px,2cqi,24px) }
@container(max-width:800px) {
  #body-wrap #post .report-data .replay .dateline { padding:16px; gap:7px 16px; align-items:baseline; min-height:79px; align-content:center }
  #body-wrap #post .report-data .banner-grid article { grid-template-columns:minmax(0,1fr); gap:8px; padding:16px 0 }
  #body-wrap #post .report-data .banner-grid article>a:first-child { gap:3px 10px }
  #body-wrap #post .report-data .banner-grid article>small { margin:0 }
}
@container(max-width:620px) {
  #body-wrap #post .report-data .memory-study .banner-grid article>a:first-child { grid-template-columns:1fr; gap:5px; padding:18px 0 }
  #body-wrap #post .report-data .memory-study .banner-grid article>a:first-child>ul { grid-area:auto; margin:8px 0 0; padding:0 }
  #body-wrap #post .report-data .draw-metrics>div { flex-basis:120px; padding-left:8px; font-size:14px; padding-right:3px }
  #body-wrap #post .report-data :is(.banner-grid,.draw-lists) li { font-size:14px }
}
@container(max-width:355px) {
  #body-wrap #post .report-data .banner-grid article:not(.memory-study article)>a:first-child { display:flex; gap:6px }
  #body-wrap #post .report-data .draw-lists li { grid-template-columns:6.3em minmax(14px,1fr) 4.4em 4.7em }
}
)css"
R"css(
/* Adventure journal | cinema and reading bar */
#body-wrap #post .report-data form.playback { display:contents }
#body-wrap #post .replay .filmstrip button { font-size:14px; padding-block:0; border:0; box-shadow:none; min-height:38px }
#body-wrap #post .replay .filmstrip button:is(:hover,:focus-visible) { color:var(--efu-white); background:var(--accent-ink) }
.replay #follow:not(:checked)~#hold { display:none }
@container(max-width:600px) {
  #body-wrap #post .report-data form.draw-dates { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:10px }
  #body-wrap #post .report-data form.draw-dates label { display:grid; gap:6px; min-width:0; width:100%; text-align:left; justify-content:stretch }
  #body-wrap #post .report-data form.draw-dates input { width:100%; min-width:0; height:44px; font:500 14px var(--book); padding:6px 7px }
  #body-wrap #post .report-data form.draw-dates button { grid-column:1/-1; width:100% }
}
@container(max-width:310px) {
  #body-wrap #post .report-data form.draw-dates label { grid-template-columns:4em minmax(0,1fr); grid-column:1/-1 }
}
#body-wrap #post .report-data .reel .still img,#body-wrap .reels .reel .still img {
  position:absolute; inset:0; width:100%; max-width:none; height:100%; margin:0; object-fit:cover; padding:0; border-radius:0
}
#body-wrap .reels .still:has(img) { background:none }
#body-wrap .reels .reel .still b {
  color:#fff; background:#0a1d3d85; box-shadow:0 4px 24px #09225245; border:1px solid #fffb;
  backdrop-filter:blur(8px); width:42px; height:42px
}
#body-wrap .reels .still b .ico { width:19px; height:19px; fill:currentColor; margin-left:2px }
#body-wrap .reels .reel .still { border-radius:15px }
#body-wrap .reels .reel .credits { display:flex; flex-wrap:wrap; gap:4px; align-items:center; padding:0 4px; color:var(--efu-secondtext); font-size:13px }
#body-wrap .reels .reel strong { padding:0 4px; font:700 16px/1.6 var(--round); color:inherit }
#body-wrap .reels .reel {
  gap:9px; padding:0 0 12px; background:none; border:0; box-shadow:none; overflow:visible; color:var(--efu-fontcolor); border-radius:16px
}
#body-wrap .reels .reel:hover { color:var(--accent-ink) }
#body-wrap .reels .reel:hover .still b { background:#193462d1; box-shadow:0 0 0 8px #fff5 }
@container(min-width:710px) {
  #body-wrap #post .report-data .reels:has(.reel:nth-child(5)) {
    display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:20px 18px
  }
  #body-wrap #post .reels:has(.reel:nth-child(5)) .reel:first-child {
    position:relative; isolation:isolate; grid-area:1/1/3/3; display:flex; justify-content:flex-end; padding:30px 22px;
    overflow:hidden; text-shadow:0 2px 12px #061c36; margin-bottom:12px; min-height:310px; border-radius:19px
  }
  #body-wrap #post .reels:has(.reel:nth-child(5)) .reel:first-child .still {
    position:absolute; inset:0; width:100%; height:100%; z-index:-1; aspect-ratio:auto; border-radius:0
  }
  #body-wrap #post .reels:has(.reel:nth-child(5)) .reel:first-child .still::after { background:linear-gradient(0deg,#091732ed,transparent 58%) }
  #body-wrap #post .reels:has(.reel:nth-child(5)) .reel:first-child .still b { width:57px; height:57px }
  #body-wrap #post .reels:has(.reel:nth-child(5)) .reel:first-child strong { font-size:22px; color:#fff }
  #body-wrap #post .reels:has(.reel:nth-child(5)) .reel:first-child .credits { color:#fff }
}
@media(max-width:1260px) {
  /* One opaque edge, with the same inset for anchors and keyboard navigation. */
  html { scroll-padding-bottom:calc(62px + env(safe-area-inset-bottom)) }
  #footer { padding-bottom:calc(58px + env(safe-area-inset-bottom)) }
  .dock {
    left:0; right:0; bottom:0; height:calc(50px + env(safe-area-inset-bottom)); place-items:center start;
    background:var(--efu-card-bg); border-top:var(--style-border-always); box-shadow:0 -5px 25px #1534570c;
    padding:4px 18px calc(4px + env(safe-area-inset-bottom)); z-index:60
  }
  .rise,.dock summary { gap:7px; display:flex; width:auto; height:39px; padding:0 12px; border:0; box-shadow:none; font:600 14px/1 var(--round) }
  .rise { bottom:calc(5px + env(safe-area-inset-bottom)); right:15px }
  .rise::after,.dock summary::after { content:attr(aria-label) }
  .dock details>div { bottom:calc(100% + 8px); left:13px; right:auto; width:max-content; max-width:calc(100vw - 26px) }
  .dock details>div a { width:auto; min-width:56px }
}
@media(max-width:1260px) and (prefers-reduced-motion:no-preference) {
  .rise,.dock { animation-range:350px 450px }
}
@media print { .dock,.rise { display:none } }
)css"
R"css(
/* Adventure journal | star atlas */
/* Selection is a native radio group. */
#body-wrap #post .report-data .orbit {
  --scene:var(--lake,var(--winter)); --glow:#9fe9ff; --sky:#dfeffb; --edge:#fff;
  position:relative; isolation:isolate; min-width:0; margin:18px 0 8px; padding:22px 12px 9px;
  color:var(--efu-fontcolor); text-align:left; font-family:var(--book); font-variant-numeric:tabular-nums;
  border-radius:22px; overflow:hidden
}
#body-wrap #post .report-data #draws .orbit { --scene:var(--city,var(--winter)); --sky:#f0ebfe; --glow:#c5b9ff }
#body-wrap #post .orbit figcaption {
  display:flex; align-items:baseline; gap:7px; padding:0 2% 5px; margin:0;
  color:var(--efu-secondtext); font:600 15px/1.25 var(--round); text-align:left
}
#body-wrap #post .orbit figcaption .ico { width:20px; height:20px; color:var(--accent-ink); align-self:center }
#body-wrap #post .orbit figcaption strong {
  color:var(--efu-fontcolor); font:700 clamp(24px,3cqi,34px)/1.15 var(--book); letter-spacing:-.035em; margin-left:5px
}
#body-wrap #post .orbit .pick-note { margin-left:auto; font-size:14px; font-weight:500 }
.orbit .pick-note::before { content:"✧"; margin-right:7px; color:var(--accent-ink) }
.orbit .sky-map {
  --hinge:44%; position:relative; margin:18px 7px 24px; padding:18px 2% 18px calc(var(--hinge) + 3%);
  background:linear-gradient(90deg,var(--efu-card-bg) 43%,var(--cut) 44%,var(--glaze) 46%,var(--efu-card-bg) 52%,var(--glaze));
  border-radius:2px; box-shadow:0 13px 22px -18px #10213960;
  perspective:1500px; isolation:isolate
}
.orbit .leaf {
  position:absolute; inset:0 auto 0 0; width:var(--hinge); overflow:hidden; isolation:isolate;
  padding:clamp(15px,3cqi,32px); background:#11213d; color:white; display:flex; flex-direction:column; justify-content:space-between;
  transform-origin:right center; border-radius:2px; box-shadow:inset -8px 0 16px #0b152735;
  opacity:0; pointer-events:none; backface-visibility:hidden
}
.orbit .leaf::before,.orbit .leaf::after { content:""; position:absolute; inset:0; pointer-events:none; z-index:-1 }
.orbit .leaf::before {
  background:linear-gradient(155deg,#08152c40,transparent 26%,#0a173296 51%,#101e3bed 88%),
    linear-gradient(0deg,color-mix(in srgb,var(--ink) 50%,transparent),transparent 75%),
    var(--chapter-image,var(--scene)) var(--offset) 35% /cover
}
.orbit .leaf::after {
  inset:8px; border:1px solid #ffebba80; border-radius:3px;
  background:linear-gradient(115deg,transparent 27%,#fff3 42%,transparent 55%) 110% 0 / 260% 100% no-repeat
}
.orbit input:checked~.leaf { opacity:1; z-index:1 }
.orbit .folio { align-self:flex-start; color:#fff7da; background:#13213f96; padding:4px 9px; letter-spacing:.1em; font:600 12px/1.4 var(--book) }
.orbit .inscription { margin-top:auto; text-shadow:0 2px 9px #081630; font:650 19px/1.45 var(--round) }
#body-wrap #post .orbit .inscription strong { display:block; color:white; font:600 clamp(32px,6.3cqi,66px)/1.2 var(--book); letter-spacing:-.045em }
#body-wrap #post .orbit .inscription small { color:#f9f1d9; font:500 14px/1.6 var(--book) }
.orbit .graduation {
  position:relative; display:flex; justify-content:space-between; margin:24px 0 2px; padding-top:11px;
  font:500 11px/1 var(--book); color:#fffae9;
  background:repeating-linear-gradient(90deg,#fff9 0 1px,transparent 1px 5%) top /100% 6px no-repeat;
  border-top:1px solid #fff5
}
.orbit .graduation::before { content:"✦"; position:absolute; left:var(--position); top:0; translate:-50% -56%; font-size:22px; color:#ffedb9; text-shadow:0 0 9px #ffd992 }
.orbit .key-row { display:flex; align-items:center; gap:5px; border-bottom:1px solid var(--cut); min-height:76px }
.orbit .orbit-part:last-child .key-row { border-bottom:0 }
#body-wrap #post .orbit .key-row label {
  flex:1; cursor:pointer; display:grid; grid-template-columns:1fr auto; align-items:baseline; column-gap:7px;
  color:var(--efu-fontcolor); font:600 16px/1.5 var(--book); padding:9px 0
}
.orbit .key-row span::before { content:"✦"; display:inline-block; color:var(--ink); margin-right:7px }
.orbit .key-row small { grid-column:1/-1; font:500 13px/1.5 var(--book); color:var(--efu-secondtext) }
.orbit .key-row b { font-size:20px; letter-spacing:-.03em }
.orbit .key-row a { padding:4px; color:var(--accent-ink) }
.orbit input:focus-visible~.key-row label { outline:2px solid var(--accent-ink); outline-offset:2px }
.orbit input:checked~.key-row b { text-decoration:underline var(--ink) 2px; text-underline-offset:.25em }
.orbit input:checked~.key-row span::before { scale:1.48; rotate:45deg }
@container(max-width:650px) {
  .orbit .sky-map { --hinge:100%; padding:198px 10px 6px; margin-inline:0; background:var(--efu-card-bg) }
  .orbit .leaf { height:192px; padding:15px 22px; transform-origin:center bottom; border-radius:10px 10px 2px 2px }
  .orbit .inscription { font-size:16px }
  .orbit .graduation { margin-top:14px }
  .orbit .key-row { min-height:56px }
  #body-wrap #post .orbit .key-row label { font-size:14px }
  .orbit .key-row small { font-size:12px }
  #body-wrap #post .orbit .pick-note { display:none }
}
@media(prefers-reduced-motion:no-preference) {
  .orbit .leaf { transition:opacity .38s }
  .orbit input:checked~.leaf { animation:turn-leaf .68s cubic-bezier(.17,.74,.2,1) }
  .orbit input:checked~.leaf::after { animation:turn-light 1.05s ease-out }
  .orbit input:checked~.leaf .inscription { animation:ink-in .42s .18s backwards }
  .orbit .key-row span::before { transition:rotate .4s,scale .35s }
  .orbit .key-row label { transition:translate .3s }
  .orbit .key-row label:hover { translate:3px 0 }
  @keyframes turn-leaf { from { transform:rotateY(78deg); filter:brightness(.56) } }
  @keyframes turn-light { from { background-position:0 0 } }
  @keyframes ink-in { from { translate:0 9px; opacity:.65 } }
  @container(max-width:650px) {
    .orbit input:checked~.leaf { animation-name:lift-leaf }
    @keyframes lift-leaf { from { transform:rotateX(-64deg); filter:brightness(.55) } }
  }
}
)css"
R"css(
@media (prefers-reduced-motion:no-preference) {
  #body-wrap .resting .braid label::before,#body-wrap .resting .filmstrip label::after,
  #body-wrap .resting :is(.moment,.spark,.streak,.shooting-star,.flow-light,.wave-glass,.glimmer) {
    animation-play-state:paused!important
  }
  #body-wrap .reel.lit .still img,#body-wrap .tile.lit .portrait {
    transform:perspective(680px) rotateX(var(--rx,0deg)) rotateY(var(--ry,0deg)) scale(1.07)
  }
  #body-wrap .reel.lit .still b .ico,#body-wrap #post .report-data .reels .still b .ico,#body-wrap .reels .reel .still b .ico { color:white; stroke:white; fill:white }
  #body-wrap .tile.lit,#body-wrap .recent-post-item.lit {
    background-image:radial-gradient(ellipse 70% 110% at var(--mx) var(--my),color-mix(in srgb,var(--accent-ink) 10%,transparent),transparent)
  }
}

)css"
R"css(
/* Adventure journal | tide chart */
/* The top seam is fixed to the data. Only its reflections and refracted
   light move so pausing or moving a pointer never changes an observation. */
#body-wrap #post .report-data .hour-plot {
  --crest:#219bb7; --deep-water:#4765d1; --skyline:#6960db; --pearl:#dafbff;
  margin:18px 0; padding:18px 21px 13px; border:0; isolation:isolate; position:relative;
  background:linear-gradient(135deg,color-mix(in srgb,var(--crest) 8%,var(--efu-card-bg)),color-mix(in srgb,var(--deep-water) 7%,var(--efu-card-bg)));
  border-radius:18px; box-shadow:inset 0 0 0 1px color-mix(in srgb,var(--crest),transparent 84%); min-width:0
}
#body-wrap #post .report-data .hour-plot.lit {
  background:radial-gradient(ellipse at var(--mx,50%) var(--my,50%),color-mix(in srgb,var(--crest) 11%,transparent),transparent 59%),
    linear-gradient(135deg,color-mix(in srgb,var(--crest) 8%,var(--efu-card-bg)),color-mix(in srgb,var(--deep-water) 7%,var(--efu-card-bg)))
}
#body-wrap #post .report-data .draw-clock .hour-plot { --crest:#7360d7; --deep-water:#914cbd; --skyline:#d0668f }
#body-wrap #post .report-data .hour-plot .hour-key { display:flex; flex-wrap:wrap; align-items:center; gap:6px 16px; margin:0 }
#body-wrap #post .report-data .hour-key strong { font:600 17px/1.4 var(--round); color:var(--efu-fontcolor) }
#body-wrap #post .report-data .hour-key b { color:var(--accent-ink); font:600 15px/1.35 var(--round); padding:0; background:none; margin-left:auto }
#body-wrap #post .report-data .hour-key span { font:500 14px/1.4 var(--book); color:var(--efu-secondtext) }
#body-wrap #post .report-data .current {
  --height:clamp(150px,23cqi,239px); margin:40px 3px 42px; grid-template-columns:repeat(var(--slots),minmax(0,1fr)); color:var(--crest);
  background:repeating-linear-gradient(0deg,color-mix(in srgb,var(--crest),transparent 83%) 0 1px,transparent 1px 25%)
}
#body-wrap #post .current .unpublished {
  background:repeating-linear-gradient(-54deg,color-mix(in srgb,var(--crest),transparent 89%) 0 1px,transparent 1px 7px)
}
#body-wrap #post .current.by-day .unpublished { border-radius:0 }
#body-wrap #post .current .peak i::before,#body-wrap #post .current [data-point]:hover i::before {
  content:""; position:absolute; inset:-6px; border:1px solid; border-radius:50%
}
#body-wrap #post .current [data-point]:hover { background:linear-gradient(90deg,transparent 46%,var(--deep-water) 48% 52%,transparent 54%) }
#body-wrap #post .current [data-point]:hover i { border-color:#fff; background:var(--deep-water); box-shadow:0 0 14px var(--skyline) }
#body-wrap #post .current [data-point]:is(:hover,.traced)::after { background:#112944; color:#fff; box-shadow:0 4px 14px #12305635 }
#body-wrap #post .current.by-day>span:nth-of-type(1) small { left:0; translate:0 }
#body-wrap #post .current.by-day>span:last-child small { right:0; left:auto; translate:0 }
#body-wrap #post .report-data .current.by-day small { display:block }
#body-wrap #post .report-data .current small { margin:0; white-space:nowrap; width:max-content }
@container(max-width:570px) {
  #body-wrap #post .report-data .hour-plot { padding:14px 11px }
  #body-wrap #post .report-data .hour-key b { margin-left:0 }
  #body-wrap #post .report-data .current { --height:143px; margin:42px 4px 38px }
  #body-wrap #post .current>span:nth-child(2n):not(:hover,.peak) i { width:4px; height:4px; border-width:1px }
  #body-wrap #post .report-data .current.by-day span:not(:last-child):nth-of-type(2) small { display:none }
  #body-wrap #post .current [data-point]:nth-child(-n+11):is(:hover,.traced)::after { left:0; translate:0 -100% }
  #body-wrap #post .current [data-point]:nth-last-child(-n+10):is(:hover,.traced)::after { left:auto; right:0; translate:0 -100% }
  #body-wrap #post .report-data .current [data-point]:is(:hover,.traced)::after { font-size:12px; padding:7px }
}
@media(prefers-reduced-motion:no-preference) {
  @keyframes signal-echo { from { opacity:.96; scale:.62 } to { opacity:0; scale:2.12 } }
  .current .peak i::before,.current [data-point]:hover i::before { animation:signal-echo 2.2s ease-out infinite }
  .current [data-point] i { transition:scale .35s,box-shadow .24s }
  #body-wrap .resting .peak i::before { animation-play-state:paused }
}
)css"
R"css(

/* Only data surfaces receive depth. Keep row content in the reading plane. */
#body-wrap :is(.report-data .orbit,.report-data .daily,.report-data .cohorts,.journal-log .calendar,.hour-table,.draw-scroll) {
  --facet-color:var(--accent-ink,var(--efu-theme));
  --glaze:color-mix(in srgb,var(--facet-color) 9%,var(--efu-card-bg));
  --cut:color-mix(in srgb,var(--facet-color) 24%,var(--efu-card-bg))
}
#body-wrap :is(.daily table,table.cohorts,.calendar table,.hour-table,.draw-history) {
  font-variant-numeric:tabular-nums; font-feature-settings:"tnum"
}
#body-wrap :is(.daily table,table.cohorts,.calendar table) .lit-col { background-color:var(--glaze) }
#body-wrap #post .report-data :is(.draw-history li,.hour-table li) {
  background:none; border-bottom:var(--rule); border-radius:0; box-shadow:none
}
#body-wrap #post .report-data :is(.draw-history li,.hour-table li):is(:hover,:focus-within) { background:var(--glaze) }
#body-wrap .report-data .locator>* { box-shadow:none; background:var(--ink,var(--accent-ink)) }
)css"
R"css(
/* Keep hit areas and the scale fixed. Only the artwork and emphasis move. */
@media (prefers-reduced-motion:no-preference) {
  #nav .site-page .ico,#page-header #post-cover,.archive-cover .chapter-art,.slide img,.home-center-banner-item img {
    transition:translate .38s cubic-bezier(.22,1,.36,1),scale .6s var(--ease)
  }
  #nav .site-page.lit .ico,#page-header.lit #post-cover,.archive-cover.lit .chapter-art,
  .slide.lit img,.home-center-left.lit .home-center-banner-item img {
    translate:var(--pull-x) var(--pull-y)
  }
  #nav .site-page:not([aria-current]) {
    background-image:linear-gradient(currentColor,currentColor);
    background-repeat:no-repeat; background-position:50% 93%; background-size:0 1px;
    transition:background-size .32s cubic-bezier(.22,1,.36,1),color .25s,background-color .25s
  }
  #nav .site-page:not([aria-current]):is(:hover,:focus-visible) { background-size:65% 1px }
  #body-wrap :is(.site-page,button,.filmstrip label,summary):active { scale:.98 }
  #body-wrap .report-data details[open]>:not(summary) { animation:unfold-sheet .34s cubic-bezier(.22,1,.36,1) }
  @keyframes unfold-sheet { from { opacity:.25; translate:0 -6px } }
  .report-data details[open] :is(.draw-history,.hour-table)>li:nth-child(-n+6) {
    animation:place-sheet .42s cubic-bezier(.22,1,.36,1) backwards
  }
  @keyframes place-sheet { from { opacity:.45; transform:perspective(900px) translateY(8px) rotateX(-9deg) } }
  .report-data details[open] :is(.draw-history,.hour-table)>li:nth-child(2) { animation-delay:35ms }
  .report-data details[open] :is(.draw-history,.hour-table)>li:nth-child(3) { animation-delay:70ms }
  .report-data details[open] :is(.draw-history,.hour-table)>li:nth-child(4) { animation-delay:105ms }
  .report-data details[open] :is(.draw-history,.hour-table)>li:nth-child(5) { animation-delay:140ms }
  .report-data details[open] :is(.draw-history,.hour-table)>li:nth-child(6) { animation-delay:175ms }
  @supports (animation-timeline:view()) {
    @keyframes open-landscape { from { clip-path:inset(0 12% 0 0 round 14px) } to { clip-path:inset(0 round 0) } }
    .recent-post-item .post_cover img,.report-data .still img {
      animation:open-landscape linear both; animation-timeline:view(); animation-range:entry 0% entry 75%
    }
  }
}

)css"
R"css(
@font-face { font-family:JournalIcons; src:url('/assets/lucide-v1.woff2') format('woff2'); font-display:block;
  unicode-range:U+E041-E60C }
.ico[data-icon] { display:inline-grid; place-items:center; font:normal 1em/1 JournalIcons; text-indent:0; letter-spacing:0; text-align:center }
.ico[data-icon]::before { content:attr(data-icon); font:inherit; line-height:1; text-transform:none }
.tide i { position:absolute; inset:auto auto 0 0; width:200%; height:70%; background:currentColor;
 clip-path:polygon(0.000% 30.00%,2.083% 17.00%,4.167% 7.48%,6.250% 4.00%,8.333% 7.48%,10.417% 17.00%,12.500% 30.00%,14.583% 43.00%,16.667% 52.52%,18.750% 56.00%,20.833% 52.52%,22.917% 43.00%,25.000% 30.00%,27.083% 17.00%,29.167% 7.48%,31.250% 4.00%,33.333% 7.48%,35.417% 17.00%,37.500% 30.00%,39.583% 43.00%,41.667% 52.52%,43.750% 56.00%,45.833% 52.52%,47.917% 43.00%,50.000% 30.00%,52.083% 17.00%,54.167% 7.48%,56.250% 4.00%,58.333% 7.48%,60.417% 17.00%,62.500% 30.00%,64.583% 43.00%,66.667% 52.52%,68.750% 56.00%,70.833% 52.52%,72.917% 43.00%,75.000% 30.00%,77.083% 17.00%,79.167% 7.48%,81.250% 4.00%,83.333% 7.48%,85.417% 17.00%,87.500% 30.00%,89.583% 43.00%,91.667% 52.52%,93.750% 56.00%,95.833% 52.52%,97.917% 43.00%,100.000% 30.00%,100% 100%,0 100%) }
.tide i:first-child { height:96%; opacity:.28 }
.tide i:nth-child(2) { opacity:.55; height:84% }
.tide i:last-child { height:55% }
.water,.thread { position:absolute; inset:0; pointer-events:none; z-index:-1 }
.thread { --slots:var(--days); filter:drop-shadow(0 5px 3px #0b1b393d) }
.thread b,.thread em,.water em {
  position:absolute; left:calc((var(--slot) + .5)*100% / var(--slots)); top:0; width:calc(100% / var(--slots) + .6px); height:100%;
}
.thread em,.water em {
  --y0:calc(var(--a)*1.000 + var(--b)*0);
  --y1:calc(var(--a)*0.972 + var(--b)*0.028);
  --y2:calc(var(--a)*0.896 + var(--b)*0.104);
  --y3:calc(var(--a)*0.784 + var(--b)*0.216);
  --y4:calc(var(--a)*0.648 + var(--b)*0.352);
  --y5:calc(var(--a)*0.500 + var(--b)*0.5);
  --y6:calc(var(--a)*0.352 + var(--b)*0.648);
  --y7:calc(var(--a)*0.216 + var(--b)*0.784);
  --y8:calc(var(--a)*0.104 + var(--b)*0.896);
  --y9:calc(var(--a)*0.028 + var(--b)*0.972);
  --y10:calc(var(--a)*0.000 + var(--b)*1);
  --curve:0% var(--y0),10% var(--y1),20% var(--y2),30% var(--y3),40% var(--y4),50% var(--y5),60% var(--y6),70% var(--y7),80% var(--y8),90% var(--y9),100% var(--y10);
}
.thread em::before,.thread em::after,.thread em.in-frame>span,.water em::before,.water em::after {
  --edge:polygon(var(--curve),100% calc(var(--y10) + var(--depth)),90% calc(var(--y9) + var(--depth)),80% calc(var(--y8) + var(--depth)),70% calc(var(--y7) + var(--depth)),60% calc(var(--y6) + var(--depth)),50% calc(var(--y5) + var(--depth)),40% calc(var(--y4) + var(--depth)),30% calc(var(--y3) + var(--depth)),20% calc(var(--y2) + var(--depth)),10% calc(var(--y1) + var(--depth)),0% calc(var(--y0) + var(--depth)));
}
.thread em::before,.thread em::after,.water em::before,.water em::after { --depth:10px; content:""; position:absolute; inset:0 }
.thread em::before { --depth:8px; translate:0 -3px; clip-path:var(--edge); background:color-mix(in srgb,currentColor 67%,#0b1a38) }
.thread em::after { --depth:5px; translate:0 -3px; clip-path:var(--edge); background:linear-gradient(105deg,currentColor 20%,#faf5d8,currentColor 80%) 100% 0/340% 100% }
.thread b { width:11px; height:11px; translate:-50% -50%; rotate:45deg; background:currentColor; border:2px solid var(--efu-card-bg); z-index:1 }
.water { filter:drop-shadow(0 8px 7px #192c5524) }
.water em::before {
  --depth:5px; clip-path:var(--edge); translate:0 -1px;
  background:linear-gradient(108deg,var(--deep-water),var(--crest),var(--deep-water));
  opacity:.82
}
.water em::after {
  clip-path:var(--edge); translate:0 -9px;
  background:linear-gradient(111deg,var(--crest) 22%,var(--pearl) 48%,var(--skyline) 69%) 100% 0 /350% 100%;
  box-shadow:inset 1px 0 #fff5
}
@media(prefers-reduced-motion:no-preference) {
  .water em::after,.replay:not(.paging):has(#follow:checked):not(:has(#hold:checked)) .thread em::after {
    animation:sail 5s linear infinite; animation-delay:calc(var(--slot)*5s / var(--slots) - 5s)
  }
  @keyframes sail { to { background-position:0 0 } }
  .resting :is(.water,.thread) em::after,.resting .tide i { animation-play-state:paused!important }
}

)css"
R"css(

.type-line::after { display:none }
.cipher { position:relative }
.cipher.coded { -webkit-text-fill-color:transparent; text-shadow:none }
.cipher b { position:absolute; inset:0; pointer-events:none; font:inherit; letter-spacing:0; text-align:center }
.cipher b::before { content:attr(data-mark); -webkit-text-fill-color:currentColor }
#aside-content #card-toc .chapters .reading { background:var(--tint); color:var(--accent-ink); box-shadow:inset 2px 0 }
@media(prefers-reduced-motion:no-preference) {
  .type-line .typing { padding-inline:2px }
  .type-line .typing span { position:relative; animation:keystroke .1s steps(1,end) backwards }
  .type-line .typing span::after {
    content:""; position:absolute; inset:0 0 0 auto; width:2px; background:#fff; opacity:0;
    animation:pen .1s step-end; animation-delay:inherit
  }
  .type-line .typing span:last-child::after { animation:pen .54s var(--finish) step-end 2 }
  @keyframes keystroke { from { color:transparent; text-shadow:none; -webkit-text-fill-color:transparent } }
  @keyframes pen { 0% { opacity:1 } 62% { opacity:0 } }
  @supports (background-clip:text) {
    #body-wrap :is(.cover-copy,.chapter-copy) h1 {
      background-image:linear-gradient(100deg,#fff 35%,#abcfee 41%,#fffbe5 47%,#f9d79c 50%,#fff 56%);
      background-size:300% 100%; background-position:0 0; background-clip:text; -webkit-text-fill-color:transparent;
      animation:headline-in .85s cubic-bezier(.18,.74,.18,1) both, title-sheen 2.4s .48s both
    }
    @keyframes title-sheen { from { background-position:90% 0 } to { background-position:0 0 } }
    @keyframes headline-in { from { translate:0 13px; clip-path:inset(0 0 100% 0); filter:blur(5px) }
      to { translate:0; clip-path:inset(-50%); filter:none } }
  }
  #nav .site-page:is(:hover,:focus-visible) .ico,.film-link:is(:hover,:focus-visible) .ico {
    animation:icon-spring .55s ease-out
  }
  @keyframes icon-spring { 32% { scale:1.17; rotate:-9deg } 62% { scale:.96; rotate:3deg } }
  #body-wrap .report-data input[type=search] { transition:box-shadow .3s,background-color .3s,border-radius .38s }
  #body-wrap .report-data input[type=search]:focus {
    box-shadow:0 0 0 4px var(--tint),0 8px 16px -8px var(--accent-ink); border-radius:14px
  }
  #body-wrap :is(.language,.dock) details[open]>div,#body-wrap .language[open]>div,.dock details[open]>div {
    animation:sheet-in .45s cubic-bezier(.22,1,.36,1)
  }
  @keyframes sheet-in { from { opacity:.2; translate:0 12px; scale:.94 } }
  :is(.dock,.language,#footer_deal) a .ico { transition:scale .32s,translate .32s }
  :is(.dock,.language,#footer_deal) a:is(:hover,:focus-visible) .ico { scale:1.24; translate:0 -3px }
  :is(.dock,#footer_deal) a:has(+a:hover) .ico,:is(.dock,#footer_deal) a:hover+a .ico { scale:1.1 }
  #body-wrap :is(.to-story,.film-link,button,.segment a,.realms a):is(:hover,:focus-visible) {
    animation:button-glint .72s ease-out
  }
  @keyframes button-glint { from { box-shadow:inset 1px 0 #fff9,0 1px 2px #0f2a4222 }
    48% { box-shadow:inset 0 2px 8px #ffffff47,0 7px 16px -4px #14243c4d } }
  #footer #st-footer .footer-item { transition:translate .38s, color .25s }
  #footer #st-footer .footer-item:is(:hover,:focus-visible) { translate:5px 0; color:var(--efu-theme) }
  #footer_mini_logo:hover img { animation:icon-spring .68s }
  #body-wrap #post .report-data :is(.tile,.reel):is(:hover,:focus-within) { box-shadow:0 12px 24px -13px #15254163 }
  #body-wrap .recent-post-item .article-title { background:linear-gradient(currentColor,currentColor) left bottom / 0 1px no-repeat; transition:background-size .5s,color .3s }
  #body-wrap .recent-post-item:is(:hover,:focus-within) .article-title { background-size:100% 1px }
  #body-wrap .recent-post-item .post_cover img { transition:scale .66s,translate .7s }
  #body-wrap .recent-post-item.lit .post_cover img { scale:1.055; translate:var(--pull-x) var(--pull-y) }
  #body-wrap .landscape input:checked~.scenery .painting { transition:background-image .75s ease,scale .8s,transform .56s var(--ease) }
  #body-wrap .frames label:active i { scale:1.4 }
  #body-wrap .orbit .key-row:has(label:hover) a .ico { animation:icon-spring .5s }
  .orbit.lit .leaf::before { scale:1.04; translate:var(--pull-x) var(--pull-y) }
  .orbit .leaf::before { transition:scale .68s,translate .5s }
  .replay:has(#hold:checked) .thread em::after { animation-play-state:paused }
}
@media(forced-colors:active),print {
  #body-wrap :is(.cover-copy,.chapter-copy) h1,.cipher.coded { -webkit-text-fill-color:currentColor }
}

)css"
R"css(

/* Published game illustrations. The offline edition does not request them. */
.illustrated {
  --sky-print:url("https://webusstatic.yo-star.com/azurpromilia-jp/azurpromilia-jp-official-2026/prod/azurpromiliajpofficial2026/assets/loading-center-pc-Bzy9y50A.png");
  --paper-print:url("https://webusstatic.yo-star.com/azurpromilia-jp/azurpromilia-jp-official-2026/prod/azurpromiliajpofficial2026/assets/loading-background-C5bOglVB.png");
  --fox:url("https://azurpromiliawiki.net/img/deco/k_leafox.webp");
  --sprout:url("https://azurpromiliawiki.net/img/deco/sc_newbud.webp");
  --guide:url("https://azurpromiliawiki.net/img/kv/mascot.webp")
}
.illustrated .chapter-copy { position:relative }
.illustrated .cover-copy::before,.illustrated .chapter-copy::before {
  content:""; position:absolute; inset:0; pointer-events:none; background:var(--sky-print) center/contain no-repeat; opacity:.66; z-index:-1
}
.illustrated #body-wrap #post .report-data .empty>.ico {
  width:clamp(56px,10cqi,93px); height:auto; aspect-ratio:1; padding:0; border-radius:0;
  background:var(--fox) center/contain no-repeat
}
.illustrated:is(.draws,.memory) #body-wrap #post .report-data .empty>.ico { background-image:var(--guide) }
.illustrated #body-wrap #post .report-data .empty>.ico::before { content:none }
.illustrated #body-wrap #post .report-data .empty {
  background:linear-gradient(90deg,color-mix(in srgb,var(--efu-card-bg) 63%,transparent),var(--efu-card-bg) 88%),
             var(--sprout) left center /cover no-repeat;
  padding-inline:clamp(10px,3cqi,28px)
}
#nav .game-menu { object-fit:contain; filter:drop-shadow(0 1px 2px #12203c77) }
#page-header.nav-fixed #nav .game-menu,#page-header.not-top-img #nav .game-menu { filter:brightness(.5) sepia(.4) hue-rotate(175deg) saturate(3) }
@media(min-width:986px) {
  .front #page-header:not(.nav-fixed) #nav .game-menu { filter:brightness(0) invert(1) drop-shadow(0 1px 2px #12203c99) }
}
@media(max-width:985px) {
  #page-header #nav #menus .site-page:not([aria-current]) .game-menu { filter:brightness(.56) sepia(.55) hue-rotate(180deg) saturate(3) }
  #page-header #nav #menus .site-page[aria-current] .game-menu { filter:none }
}
.illustrated .orbit .sky-map::before {
  content:""; position:absolute; inset:0; border-radius:inherit; z-index:-1; pointer-events:none;
  background:var(--paper-print) center/cover; opacity:.13
}
.illustrated .orbit .leaf::before { background-image:linear-gradient(165deg,#0c172e21,transparent 22%,#101e3be6 88%),linear-gradient(0deg,color-mix(in srgb,var(--ink) 55%,transparent),transparent 75%),var(--chapter-image,var(--scene)) }
.orbit input:not(:checked)~.leaf { visibility:hidden }
.orbit input:not(:checked)~.leaf .specimen { pointer-events:none!important }
.orbit .leaf:has(.specimen) { min-height:0 }
#body-wrap #post .orbit .specimen {
  display:flex; align-items:center; gap:8px; pointer-events:auto; position:relative; color:white;
  margin:8px 0; text-align:left; text-decoration:none; line-height:1.35; text-shadow:0 1px 4px #0a1836;
  border-radius:0; background:linear-gradient(90deg,#0c1f3f9c,#0c1f3f88 62%,transparent); padding:5px
}
#body-wrap #post .orbit .specimen>img,#body-wrap #post .orbit .specimen>.draw-thumb {
  flex:none; width:clamp(50px,8cqi,80px); height:auto; aspect-ratio:1; object-fit:contain; margin:0; border-radius:12px;
  filter:drop-shadow(0 6px 5px #12223b5c)
}
.orbit .specimen .draw-thumb img { width:100%; height:100%; object-fit:contain }
.orbit .specimen>span:last-child { min-width:0 }
#body-wrap #post .orbit .specimen small { display:block; font:550 12px/1.4 var(--book); color:#ffedbd }
#body-wrap #post .report-data .orbit .specimen b { color:#fff; font:600 15px/1.5 var(--round); overflow-wrap:anywhere; display:-webkit-box; -webkit-line-clamp:2; -webkit-box-orient:vertical; overflow:hidden }
.orbit .sky-map:has(.specimen) { min-height:360px }
@container(max-width:650px) {
  .orbit .sky-map:has(.specimen) { padding-top:245px }
  .orbit .sky-map:has(.specimen) .leaf { height:239px }
  .orbit .leaf:has(.specimen) .folio { display:none }
  #body-wrap #post .orbit .specimen { margin:0; padding:4px; gap:6px }
  #body-wrap #post .report-data .orbit .specimen b { font-size:13px }
  .orbit .inscription { margin-top:auto }
}
@media(prefers-reduced-motion:no-preference) {
  .orbit input:checked~.leaf .specimen { animation:specimen-arrive .54s .13s cubic-bezier(.18,.85,.28,1.15) backwards }
  @keyframes specimen-arrive { from { opacity:0; transform:perspective(700px) translateZ(-75px) translateX(-24px) rotateY(22deg) } }
  .orbit .specimen>img,.orbit .specimen>.draw-thumb,.tile .avatar img,.tile .element { transition:transform .48s cubic-bezier(.22,1,.36,1) }
  .orbit .specimen:is(:hover,:focus-visible)>:first-child,.tile.lit .avatar img {
    transform:perspective(660px) rotateX(var(--rx,0deg)) rotateY(var(--ry,0deg)) translateY(-4px) scale(1.13)
  }
  .tile:is(:hover,:focus-within) .element { transform:translateY(-2px) rotate(-8deg) }
  .tile .element+.element { transition-delay:80ms }
  .illustrated .empty:is(:hover,:focus-within)>.ico { animation:icon-spring .68s }
  .illustrated .cover-copy::before,.illustrated .chapter-copy::before { animation:constellation-in 1.6s .12s ease-out backwards }
  @keyframes constellation-in { from { opacity:0; scale:.93; clip-path:inset(0 50%) } to { clip-path:inset(0) } }
}

)css"
R"css(

@media(prefers-reduced-motion:no-preference) {
  #body-wrap .report-data :is(.segment,.press-tabs) a,.report-data .trait-tabs label,
  #body-wrap #pagination .page-number,.home-center-indicator,.frames label {
    transition:color .22s,background-color .28s,scale .36s cubic-bezier(.2,.9,.3,1.7),box-shadow .26s
  }
  #body-wrap :is(.segment,.press-tabs,.trait-tabs,#pagination) :is(a,label):active { scale:.94 }
  #body-wrap .report-data .segment a[aria-current] { animation:pick-spring .48s cubic-bezier(.17,.72,.3,1.5) }
  @keyframes pick-spring { from { scale:.91 } 68% { scale:1.03 } }
  #body-wrap #post .report-data :is(.tile,.reel) { transition:box-shadow .45s,translate .42s }
  #body-wrap #post .report-data :is(.tile,.reel):is(:focus-within,:hover) { translate:0 -3px }
  #body-wrap #post .report-data .tile .tile-actions a,.footer-item,.article-meta__tags {
    transition:translate .35s,color .28s
  }
  #body-wrap #post .report-data .tile .tile-actions a:hover,.article-meta__tags:hover { translate:0 -2px }
  #body-wrap .utilities :is(.to-dark,.to-light):is(:hover,:focus-visible) .ico {
    rotate:30deg; transition:rotate .52s cubic-bezier(.19,1.6,.32,1)
  }
  #nav-toggle:checked~#menus .menus_item { animation:open-tab .38s ease-out backwards }
  #nav-toggle:checked~#menus .menus_item:nth-child(2n) { animation-delay:60ms }
  @keyframes open-tab { from { opacity:.2; translate:0 8px } }
  .replay :is(.moment,.lane) { transform-origin:0 50% }
  .replay .lane:is(:hover,:focus-within) .ico { animation:icon-spring .45s }
  @supports (animation-timeline:view()) {
    #body-wrap #post .report-data .tile,#body-wrap #post .report-data .reel,
    #body-wrap .recent-post-item,.hour-plot .water,.braid {
      animation:enter-book linear backwards; animation-timeline:view(); animation-range:entry 0% entry 45%
    }
    @keyframes enter-book { from { opacity:.45; translate:0 12px } to { opacity:1 } }
  }
}
@media (prefers-reduced-motion:reduce) {
  .water em::after,.thread em::after { background-position:100% 0 }
}

)css"
R"css(

#body-wrap :is(.segment a,.filters button,.filmstrip label,.filmstrip button,.to-story,.press-tabs a,.atlas-nav a) { position:relative }
#body-wrap .wash[aria-hidden] {
  position:absolute; inset:0; margin:0; padding:0; border-radius:inherit;
  background:currentColor; pointer-events:none; display:block; z-index:2
}
#nav-right label[for=nav-toggle] .ico { position:relative; display:grid; place-items:center }
#nav-right label[for=nav-toggle] .ico::before,#nav-right label[for=nav-toggle] .ico::after {
  position:absolute; content:""; background:currentColor; width:17px; height:2px; border-radius:4px; translate:0 -3px
}
#nav-right label[for=nav-toggle] .ico::after { translate:0 3px }
#nav-toggle:checked~#nav-right label[for=nav-toggle] .ico::before { translate:0 0; rotate:45deg }
#nav-toggle:checked~#nav-right label[for=nav-toggle] .ico::after { translate:0 0; rotate:-45deg }
#body-wrap #post .filmstrip label[for=hold]::before {
  content:""; width:11px; height:12px; background:currentColor;
  clip-path:polygon(0 0,35% 0,35% 100%,65% 100%,65% 0,100% 0,100% 100%,0 100%)
}
#body-wrap #post #hold:checked~.filmstrip label[for=hold]::before {
  clip-path:polygon(0 0,50% 25%,50% 25%,50% 25%,50% 25%,100% 50%,100% 50%,0 100%)
}
@media(prefers-reduced-motion:no-preference) {
  #nav-right label[for=nav-toggle] .ico::before,#nav-right label[for=nav-toggle] .ico::after {
    transition:translate .25s,rotate .4s cubic-bezier(.18,.86,.33,1.25)
  }
  .filmstrip label[for=hold]::before { transition:clip-path .32s }
  html:active-view-transition-type(nightfall)::view-transition-old(root) {
    animation:close-sky .56s cubic-bezier(.48,0,.24,1) both; z-index:2; mix-blend-mode:normal
  }
  @keyframes close-sky { from { clip-path:circle(145% at 94% 3%) } to { clip-path:circle(0 at 94% 3%) } }
  .orbit input:checked~.leaf .inscription strong { animation:flip-count .45s .08s backwards }
  @keyframes flip-count { from { transform:perspective(700px) rotateX(-52deg); transform-origin:center bottom } }
  #body-wrap .article-meta-wrap a:hover .ico,.article-meta-wrap a:focus-visible .ico { animation:icon-spring .46s }
  #body-wrap .orbit input:checked~.leaf .graduation::before { animation:land-star .62s cubic-bezier(.18,.82,.26,1.08) }
  @keyframes land-star { from { translate:-50% -103%; scale:.45 } }
  .illustrated #footer_deal:has(a:hover) a:not(:hover) { opacity:.78 }
}

)css"
R"css(
/* Dates remain anchored while readers compare columns and switch measures. */
#body-wrap #post .report-data .daily:has(.ledger) { overflow:visible }
.ledger {
  --stroke:color-mix(in srgb,var(--efu-fontcolor) 14%,transparent);
  --wash:color-mix(in srgb,var(--accent-ink) 7%,var(--efu-card-bg));
  --rise:light-dark(#16645e,#8cd3c4); --fall:light-dark(#914c37,#f8b691);
  margin:14px 0 0; font-variant-numeric:tabular-nums
}
.ledger .book-tabs { display:flex; gap:6px 18px; align-items:center; flex-wrap:wrap; margin-bottom:7px }
#body-wrap #post .ledger .book-tabs label {
  cursor:pointer; color:var(--efu-secondtext); font:600 14px/2.6 var(--round); position:relative; min-width:0
}
.ledger .book-tabs label::after {
  content:""; position:absolute; inset:auto 0 0; height:2px; background:var(--accent-ink); scale:0 1; transform-origin:left
}
#body-wrap #post .ledger .book-tabs :checked+label { color:var(--accent-ink) }
.ledger .book-tabs :checked+label::after { scale:1 }
.ledger .book-tabs :focus-visible+label { outline:2px solid var(--accent-ink); outline-offset:3px }
.ledger .book-tabs label:last-child { margin-left:auto }
.ledger:not(:has(tbody input:checked,#bookmarks:checked)) .book-tabs :is(#bookmarks,label:last-child) { display:none }
#body-wrap #post .ledger .ledger-scroll {
  overflow:auto; max-height:min(62svh,540px); border-block:1px solid var(--stroke);
  background:var(--efu-card-bg); scroll-padding:46px 0 0 112px; outline-offset:3px
}
#body-wrap #post .ledger table { display:table; table-layout:auto; width:100%; max-width:none; border-spacing:0; border:0; border-collapse:separate; margin:0 }
#body-wrap #post .ledger table thead { position:static; display:table-header-group; clip-path:none; width:auto; overflow:visible }
#body-wrap #post .ledger table tbody { display:table-row-group }
#body-wrap #post .ledger table tr { display:table-row; background:none; border:0; padding:0 }
#body-wrap #post .ledger table :is(td,th) {
  display:table-cell; box-sizing:border-box; width:auto; min-width:0; padding:0 10px; height:43px; text-align:right;
  font:500 14px/1.4 var(--book); font-variant-numeric:tabular-nums; white-space:nowrap;
  color:var(--efu-fontcolor); background:var(--efu-card-bg); border:0; border-bottom:1px solid var(--stroke);
  vertical-align:middle; overflow:visible; transition:background-color .16s
}
#body-wrap #post .ledger table td::before { content:none }
#body-wrap #post .ledger table tr>:first-child { position:sticky; left:0; z-index:2; text-align:left; padding-left:0 }
#body-wrap #post .ledger table thead th { position:sticky; top:0; z-index:3; font-size:13px; color:var(--efu-secondtext); font-weight:600; white-space:nowrap }
#body-wrap #post .ledger table thead th:first-child { z-index:4; padding-left:12px }
#body-wrap #post .ledger table tbody tr:is(:hover,:focus-within,:has(:checked))>*,#body-wrap #post .ledger table .lit-col { background:var(--wash) }
#body-wrap #post .ledger table tbody td:hover { color:var(--accent-ink); background:color-mix(in srgb,var(--accent-ink) 13%,var(--efu-card-bg)) }
#body-wrap #post .ledger table .amount { font-weight:700 }
#body-wrap #post .ledger table .gain { color:var(--rise) }
#body-wrap #post .ledger table .loss { color:var(--fall) }
#body-wrap #post .ledger table .unknown { color:var(--efu-secondtext) }
#body-wrap #post .ledger th a { color:inherit; text-decoration:none; font-weight:500; display:inline-flex; align-items:center }
#body-wrap #post .ledger th a:hover { color:var(--accent-ink); text-decoration:underline }
#body-wrap #post .ledger th label {
  display:inline-grid; place-items:center; position:relative; width:34px; height:40px; color:var(--efu-secondtext); cursor:pointer; margin:0
}
#body-wrap #post .ledger th label input { position:absolute; inset:0; width:100%; height:100%; opacity:0; cursor:pointer; margin:0 }
.ledger th label span { pointer-events:none; opacity:.58; font-size:16px }
.ledger th :checked+span { opacity:1; color:var(--accent-ink); scale:1.23 }
.ledger th :focus-visible+span { outline:2px solid currentColor }
#body-wrap #post .ledger table .plot { width:33%; padding:0 12px; min-width:90px; font-size:12px }
.ledger .plot>span:first-child { float:left; margin-right:4px }
.ledger .plot>div { --point:var(--event-point) }
.ledger .plot em { --prior:var(--event-prior) }
.ledger.paired:has(#sampling:checked) .plot>div { --point:var(--sample-point) }
.ledger.paired:has(#sampling:checked) .plot em { --prior:var(--sample-prior) }
.ledger:not(:has(#sampling:checked)) .scale-base,
.ledger.paired:has(#sampling:checked) .scale-total { display:none }
.ledger .plot>div { position:relative; height:100%; pointer-events:none }
.ledger .plot b {
  position:absolute; z-index:1; left:var(--point); top:50%; width:7px; height:7px; translate:-50% -50%;
  rotate:45deg; background:var(--accent-ink); outline:2px solid var(--efu-card-bg)
}
.ledger .plot em {
  position:absolute; inset:50% 0 -50%; z-index:1; background:var(--accent-ink); opacity:.52;
  clip-path:polygon(calc(var(--point) - 1px) 0,calc(var(--point) + 1px) 0,calc(var(--prior) + 1px) 100%,calc(var(--prior) - 1px) 100%)
}
.ledger .plot div b { z-index:1 }
#body-wrap #post .ledger:not(:has(#composition:checked)) table .category,
#body-wrap #post .ledger:not(:has(#volume:checked)) table .change,
#body-wrap #post .ledger:not(.paired):not(:has(#volume:checked)) table .plot,
#body-wrap #post .ledger:has(#composition:checked) table .plot,
#body-wrap #post .ledger:has(#composition:checked) table :is(.base,.rate),
#body-wrap #post .ledger:has(#bookmarks:checked):has(tbody :checked) tbody tr:not(:has(:checked)),
.ledger:has(#bookmarks:checked):has(tbody :checked) .plot em { display:none }
#body-wrap #post .ledger table th.category { color:var(--efu-fontcolor); box-shadow:inset 0 -2px var(--tone) }
#body-wrap #post .ledger .ledger-hint { color:var(--efu-secondtext); font-size:13px; margin:10px 0; line-height:1.65 }
@container(max-width:730px) {
  #body-wrap #post .ledger:has(#volume:checked) table :is(.base,.rate) { display:none }
  #body-wrap #post .ledger table :is(th,td) { padding-inline:7px; font-size:13px }
  #body-wrap #post .ledger table thead th { font-size:12px }
  .ledger time span { display:none }
}
@container(max-width:430px) {
  #body-wrap #post .ledger table .plot { min-width:43px; width:25%; padding-inline:5px }
  #body-wrap #post .ledger table thead .plot { font-size:11px; white-space:nowrap }
  #body-wrap #post .ledger table :is(th,td) { padding-inline:5px }
  #body-wrap #post .ledger th label { width:27px }
  .ledger .book-tabs { gap:2px 11px }
}
@media(prefers-reduced-motion:no-preference) {
  .ledger .book-tabs label::after,.ledger th label span,.ledger .plot b { transition:scale .35s cubic-bezier(.22,.84,.34,1.36) }
  .ledger th label:hover span,.ledger tr:is(:hover,:focus-within) .plot b { scale:1.42 }
  .ledger :is(.change,.category,.base,.rate,.plot) { animation:register .34s ease-out }
  @keyframes register { from { opacity:.45; translate:3px 0 } }
}

)css"
R"css(

#home .recent-post-item .post_cover { overflow:hidden }
#body-wrap #home .recent-post-item .post_cover:not(:has(img)) { display:none }
#body-wrap #home .recent-post-item:has(.post_cover:not(:has(img))) { height:auto; min-height:0 }
#body-wrap #home .recent-post-item .post_cover:not(:has(img))+.recent-post-info { width:100%; min-height:0; padding:20px }
#body-wrap #home .recent-post-item .post_cover img.lens {
  position:absolute; inset:0; z-index:1; pointer-events:none; animation:none; transition:none;
  transform-origin:var(--focus); transform:scale(1.42); scale:1.055; translate:var(--pull-x) var(--pull-y);
  clip-path:circle(44px at var(--focus)); filter:contrast(1.04)
}
#body-wrap #home :is(.report-wild,.report-hatch) .post_cover img.lens { left:-18%; top:-9% }
#body-wrap #post .ledger .ledger-scroll { scrollbar-width:thin; scrollbar-color:var(--cut) transparent }
#body-wrap #post .ledger table thead th { background:var(--efu-card-bg); border-bottom-color:var(--cut,var(--stroke)) }
#body-wrap #post .ledger table thead .plot { font-size:11px }
#body-wrap #post .ledger table th:first-child { box-shadow:1px 0 var(--stroke) }
#body-wrap #post .ledger table .gain { color:var(--rise) }
#body-wrap #post .ledger table .loss { color:var(--fall) }
#body-wrap #post .ledger table tbody tr:has(:checked) th { color:var(--accent-ink) }
#body-wrap #post .ledger table tbody tr:has(:checked) th::after {
  content:""; position:absolute; inset:auto 0 0; height:1px; background:var(--accent-ink); transform-origin:left
}

.ledger .plot div::before { content:""; position:absolute; inset:0; background:repeating-linear-gradient(90deg,var(--stroke) 0 1px,transparent 1px 50%); opacity:.48 }
.ledger .plot div::after { content:""; position:absolute; top:50%; left:var(--point); translate:-50% -50%; width:13px; height:13px; border-radius:100%; border:1px solid var(--accent-ink); opacity:0 }
.ledger tbody tr:is(:hover,:focus-within,:has(:checked)) .plot div::after { opacity:.66 }
#body-wrap #post .orbit .sky-map { background:var(--efu-card-bg); border-block:1px solid var(--cut); box-shadow:none }
.orbit .leaf::after { inset:0; border:0; border-radius:0; background:linear-gradient(90deg,transparent 95%,#0c1a3340) }
.orbit .folio { background:none; text-shadow:0 1px 6px #11213d; padding-inline:0 }
.orbit .key-row { border-bottom-color:color-mix(in srgb,var(--efu-fontcolor) 14%,transparent) }
.orbit .key-row span { display:flex; align-items:center; gap:5px }
.orbit .key-row span::after { content:""; flex:1; margin-inline:5px 10px; border-bottom:1px dotted var(--cut) }
.orbit input:checked~.key-row span::after { border-color:var(--ink) }
#body-wrap #post .report-data .orbit .specimen { border:0; box-shadow:none; background:linear-gradient(90deg,#0b203a96,#0b203a74 62%,transparent) }
#body-wrap .report-data .locator>* { border-radius:0; box-shadow:none }
@media(prefers-reduced-motion:no-preference) {
  @keyframes pencil { from { scale:0 1 } }
  .ledger tbody tr:has(:checked) th::after,.orbit input:checked~.key-row span::after {
    animation:pencil .48s cubic-bezier(.2,.66,.26,1); transform-origin:left
  }
  .ledger .plot div::after { transition:opacity .25s,left .44s var(--ease) }
  .ledger .plot em { animation:trace-in .45s ease-out backwards; transition:clip-path .44s var(--ease) }
  @keyframes trace-in { from { opacity:0; transform:scaleY(.08); transform-origin:top } to { transform-origin:top } }
  .ledger .plot b { transition:scale .35s,rotate .4s,left .44s var(--ease) }
  .ledger tr:has(:checked) .plot b { rotate:135deg }
  .ledger tbody tr:has(:checked) th label span { animation:star-mark .55s cubic-bezier(.26,.64,.24,1.2) }
  @keyframes star-mark { from { rotate:-135deg; scale:.26 } }
  #body-wrap .tile.lit .avatar img { transform-origin:50% 85% }
  .tiles .tile:has(+.lit) .avatar img,.tiles .tile.lit+.tile .avatar img { transform:translateY(-2px) scale(1.045) }
  .home-center-indicators input:checked+label { animation:tick-settle .46s ease-out }
  @keyframes tick-settle { 35% { scale:1.26 .88 } }
  #body-wrap .report-data .orbit .specimen:is(:focus-visible,:hover) b { animation:ink-in .35s }
}
@media(prefers-reduced-motion:reduce) { .lens { display:none } }

)css"
R"css(

/* Field journal. Artwork is loaded only for the edition that uses it. */
.illustrated {
  --field-log:url("https://promilia.ennead.cc/images/ui/icon/readings/tex_icon_readings_charlulu03.webp");
  --downy:url("https://azurpromiliawiki.net/img/deco/k_downybrinny.webp");
  --chen:url("https://azurpromiliawiki.net/img/deco/sc_chen.webp");
  --cloud:url("https://azurpromiliawiki.net/img/deco/cloud_bank.webp");
  --sprig:url("https://webstatic.manjuu.com/web/static/azurpromilia.manjuu.com/assets/tree-bg-C1hFPXjp.png");
  --guide-bird:url("https://webstatic.manjuu.com/web/static/azurpromilia.manjuu.com/assets/map-mascot-B-yLW-1M.png");
  --sky-dust:url("https://webstatic.manjuu.com/web/static/azurpromilia.manjuu.com/assets/decoration-DOhy1SVA.png");
  --coast:var(--sprout); --companion:var(--fox)
}
.illustrated.hatch { --coast:var(--chen); --companion:var(--downy) }
.illustrated.draws { --coast:var(--chen); --companion:var(--guide) }
.illustrated.memory { --coast:var(--chapter-image); --companion:var(--field-log) }
@media (min-width:986px) and (max-width:1350px) {
  #page-header #nav #menus .site-page { padding-inline:8px; font-size:14px; gap:4px }
}
/* Leave enough room for the language, colour and reading controls even
   with the longer Japanese section names and the guide in eighth place. */
@media(min-width:986px) and (max-width:1450px) {
  #page-header #nav #menus .menus_items:has(>:nth-child(8)) { translate:-22px 0 }
}
@media(min-width:986px) and (max-width:1050px) {
  #page-header #nav #menus .menus_items:has(>:nth-child(8)) .site-page { padding-inline:6px }
}
@media(max-width:985px) {
  #page-header #nav #menus .menus_items .menus_item:nth-child(7):last-child { grid-column:1/-1 }
  #page-header #nav #menus .menus_items .menus_item:nth-child(n+7) a.site-page {
    height:48px; flex-direction:row; gap:5px; padding-inline:3px
  }
}
@media(min-width:660px) and (max-width:985px) {
  #page-header #nav #menus .menus_items:has(>:nth-child(8)) { grid-template-columns:repeat(4,minmax(0,1fr)) }
}
@media(max-width:659px) {
  #page-header #nav #menus .menus_items:has(>:nth-child(8)) { grid-template-columns:repeat(6,minmax(0,1fr)) }
  #page-header #nav #menus .menus_items:has(>:nth-child(8)) .menus_item { grid-column:span 2 }
  #page-header #nav #menus .menus_items:has(>:nth-child(8)) .menus_item:nth-child(n+7) { grid-column:span 3 }
}
#body-wrap #post .report-data .notice-lead {
  position:relative; isolation:isolate; display:flex; align-items:center; min-height:215px; color:#fff;
  padding:clamp(21px,4cqi,40px); margin:14px 0 30px; overflow:hidden; border-radius:3px 20px 3px 20px;
  background:linear-gradient(102deg,#0f263ef5,#12395eca 45%,#0c264629),var(--lake,none) center 58%/cover,#182f46
}
#body-wrap #post .report-data .notice-lead::before {
  content:""; position:absolute; inset:7px; pointer-events:none; border:1px solid #ece8c259; border-radius:1px 14px 1px 14px
}
#body-wrap #post .notice-lead div { width:76%; z-index:1; text-shadow:0 1px 7px #03172e }
#body-wrap #post .report-data .notice-lead small { color:#f8e9bd; font:550 14px/1.6 var(--book) }
#body-wrap #post .report-data .notice-lead h2 { color:white; font:650 clamp(23px,3.4cqi,34px)/1.4 var(--round); margin:12px 0 5px }
#body-wrap #post .report-data .notice-lead p { color:#f3f6ff; font:500 15px/1.7 var(--book); margin:0 }
.illustrated .notice-lead::after {
  content:""; position:absolute; width:30%; inset:10% 0 12% auto; background:var(--field-log) center/contain no-repeat;
  filter:drop-shadow(0 12px 16px #0b162b70); rotate:-10deg; pointer-events:none
}
#body-wrap #post .report-data .notice-lead.concentrated small { color:#ffdb9c }
#body-wrap #post .report-data .notice-lead.concentrated .ico { color:#ffd078 }
#body-wrap #post .report-data .notice-grid { margin:12px 0 28px; table-layout:fixed; border-block:1px solid var(--cut); background:none }
#body-wrap #post .report-data .notice-grid tr>:first-child { text-align:left; width:44%; font-weight:550 }
#body-wrap #post .report-data .notice-grid :is(td,th) { padding:10px 7px; text-align:right; font-variant-numeric:tabular-nums }
#body-wrap #post .report-data .notice-grid thead th { color:var(--accent-ink); background:var(--tint) }
#body-wrap #post .report-data .notice-grid tbody tr+tr :is(th,td) { border-top:1px solid var(--stroke) }
#body-wrap #post .report-data .notice-grid .lit-col { background:var(--tint) }
#body-wrap #post .report-data .notice-grid td:nth-child(2) { font-weight:650 }
#body-wrap #post .report-data .notice-days .current:not(.by-day) small { display:block; white-space:nowrap }
@container(max-width:540px) {
  #body-wrap #post .notice-lead div { width:100% }
  #body-wrap #post .notice-lead div>*:first-child { display:block; max-width:75% }
  .illustrated .notice-lead::after { width:21%; inset:5% 5% auto auto; aspect-ratio:1 }
  #body-wrap #post .report-data .notice-grid :is(td,th) { font-size:13px; padding:9px 4px }
}
@media(prefers-reduced-motion:no-preference) {
  .illustrated .notice-lead::after { animation:airmail .8s cubic-bezier(.15,.8,.22,1) both }
  @keyframes airmail { from { translate:45% 20%; rotate:9deg; opacity:0 } }
  #body-wrap #post .report-data .notice-grid tbody tr { transition:background .25s }
}

)css"
R"css(

/* Project the same point coordinates onto the ridge face and the silk edges. */
.projection { display:block; position:absolute; pointer-events:none; max-width:none!important; margin:0!important }
.current .projection { width:100%; height:100%; inset:0 }
.current.painted .water em { visibility:hidden }
html[data-theme=dark] { --night-crest:#6dcfce; --night-draw:#d9a7e4 }
@media(prefers-color-scheme:dark) {
  html[data-theme=auto] { --night-crest:#6dcfce; --night-draw:#d9a7e4 }
}
#body-wrap #post .report-data .hour-plot {
  --crest:var(--night-crest,#227e84); --deep-water:#386285; --skyline:#71b8bc;
  position:relative; isolation:isolate; background:var(--efu-card-bg); border-radius:0; padding:20px 1.8% 14px;
  border-top:1px solid var(--cut); border-bottom:1px solid var(--cut)
}
#body-wrap #post .report-data .draw-clock .hour-plot { --crest:var(--night-draw,#795486); --deep-water:#584884; --skyline:#b58097 }
#body-wrap #post .report-data .hour-plot::before {
  content:""; position:absolute; inset:0; z-index:-2; opacity:.19; pointer-events:none;
  background:var(--coast,none) center 35%/cover no-repeat;
  mask-image:linear-gradient(transparent,#000 40%,#000b 77%,transparent 99%)
}
#body-wrap #post .report-data .hour-plot.lit { background:var(--efu-card-bg) }
#body-wrap #post .report-data .hour-chart.current { color:var(--crest) }
#body-wrap #post .report-data .current i { color:var(--crest); width:7px; height:7px; border-width:1.5px }
#body-wrap #post .report-data .current .peak i { width:11px; height:11px; color:#ac6c32; background:#fff2c7; border:2px solid; box-shadow:none }
#body-wrap #post .report-data .current :is(span,a):hover i { color:var(--accent-ink); background:var(--efu-card-bg) }
#body-wrap #post .report-data .current [data-point]:is(:hover,.traced)::after { border-radius:4px; font-variant-numeric:tabular-nums }
#body-wrap #post .report-data .orbit { padding:8px 0; border-radius:0; margin-block:14px }
#body-wrap #post .orbit figcaption { padding-inline:0 }
#body-wrap #post .orbit .sky-map { --hinge:36%; margin:13px 0 8px; padding:22px 0 22px calc(var(--hinge) + 2.4%) }
#body-wrap #post .orbit .sky-map:has(.projection) { padding-right:30% }
#body-wrap #post .orbit .sky-map .projection {
  inset:19px 1px auto auto; height:calc(100% - 38px); width:28.8%
}
#body-wrap #post .orbit .sky-map::before {
  opacity:.12; background:var(--coast) right bottom/cover no-repeat;
  mask-image:linear-gradient(110deg,transparent 30%,#000)
}
#body-wrap #post .orbit .leaf { border-radius:3px 20px 3px 3px; padding:19px; box-shadow:none }
#body-wrap #post .orbit .leaf::after { border-radius:2px 13px 2px 2px }
#body-wrap #post .orbit .key-row { min-height:72px; gap:1px }
#body-wrap #post .orbit .key-row label { min-width:0; font-weight:550; font-size:15px }
#body-wrap #post .orbit .key-row b { font-variant-numeric:tabular-nums; font-weight:600; color:var(--efu-fontcolor) }
#body-wrap #post .orbit .key-row span::after { content:none }
#body-wrap #post .orbit :checked~.key-row b { color:var(--accent-ink); text-decoration:none }
#body-wrap #post .orbit .key-row a { display:grid; place-items:center; min-width:27px; height:40px; padding:2px }
#body-wrap #post .orbit .key-row small { font-size:13px }
#body-wrap #post .orbit .leaf .inscription strong { font-size:clamp(34px,5.6cqi,56px) }
@container(max-width:795px) {
  #body-wrap #post .orbit .sky-map { --hinge:100%; padding:220px 3px 12px }
  #body-wrap #post .orbit .sky-map:has(.projection) { padding-right:42% }
  #body-wrap #post .orbit .sky-map .leaf { height:208px; padding:17px 22px; border-radius:4px 18px 4px 4px; transform-origin:center bottom }
  #body-wrap #post .orbit .sky-map .projection { top:222px; height:calc(100% - 236px); width:40% }
  #body-wrap #post .orbit .specimen { margin:0; padding:0; max-width:65% }
  #body-wrap #post .orbit .leaf:has(.specimen) .folio { display:none }
  #body-wrap #post .orbit .leaf .inscription { position:absolute; bottom:57px; right:23px; text-align:right }
  #body-wrap #post .orbit .key-row { min-height:60px }
  #body-wrap #post .orbit .key-row small { font-size:12px }
  #body-wrap #post .orbit .leaf .graduation { margin-top:auto }
}
@container(max-width:550px) {
  #body-wrap #post .orbit .sky-map:has(.projection) { padding-right:34% }
  #body-wrap #post .orbit .sky-map .projection { width:33% }
  #body-wrap #post .orbit .key-row label { font-size:14px; column-gap:2px }
  #body-wrap #post .orbit .key-row b { font-size:16px }
  #body-wrap #post .orbit .key-row span::before { margin-right:4px }
  #body-wrap #post .orbit .leaf .inscription { bottom:51px }
  #body-wrap #post .orbit .leaf .inscription span { font-size:14px }
  #body-wrap #post .orbit .leaf .inscription small { font-size:12px }
  #body-wrap #post .orbit .specimen { max-width:100% }
  #body-wrap #post .orbit .specimen>img,#body-wrap #post .orbit .specimen .draw-thumb { width:43px }
  #body-wrap #post .orbit .sky-map .leaf { padding:15px 17px }
}
@container(max-width:355px) {
  #body-wrap #post .orbit .sky-map:has(.projection) { padding-right:28% }
  #body-wrap #post .orbit .sky-map .projection { width:27% }
  #body-wrap #post .orbit .key-row span::before { display:none }
  #body-wrap #post .orbit .key-row a { min-width:21px }
  #body-wrap #post .orbit .key-row b { font-size:15px }
  #body-wrap #post .orbit .key-row label { font-size:13px }
  #body-wrap #post .orbit .key-row small { font-size:11px }
}
@media (prefers-reduced-motion:no-preference) {
  .painted .projection { animation:paint-page 1.25s cubic-bezier(.18,.74,.31,1) both }
  @keyframes paint-page { from { clip-path:inset(0 100% 0 0) } to { clip-path:inset(0) } }
  .resting .projection { animation-play-state:paused }
}
@media (forced-colors:active),print {
  #body-wrap #post .orbit .sky-map:has(.projection) { padding-right:0 }
  .projection { display:none }
  .current.painted .water em { visibility:visible }
}

)css"
R"css(

/* The catalogue remains available even before a region has any reports. */
.illustrated #body-wrap #post .report-data .empty {
  background-image:linear-gradient(94deg,color-mix(in srgb,var(--efu-card-bg) 74%,transparent),var(--efu-card-bg) 78%),var(--coast)
}
.illustrated #body-wrap #post .report-data .empty>.ico { background-image:var(--companion) }
.illustrated #body-wrap #post .report-data .plates {
  position:relative; margin-top:24px; padding:20px 0 0; isolation:isolate; border-top:1px solid var(--cut)
}
.plates::before {
  content:""; position:absolute; pointer-events:none; z-index:-1; inset:0;
  background:var(--sprig) 98% 5%/auto 95% no-repeat; opacity:.14
}
#body-wrap #post .report-data .plates h3 { font:680 19px/1.6 var(--book); margin:0 }
#body-wrap #post .report-data .plates p { color:var(--muted); margin:1px 0 18px; font-size:14px }
.plates>div { display:grid; grid-template-columns:repeat(6,minmax(0,1fr)); align-items:start; gap:16px 1px }
#body-wrap #post .report-data .plates a {
  display:grid; grid-template-rows:auto auto auto auto; gap:5px; padding:5px 2px; align-items:center; justify-items:center;
  color:var(--efu-fontcolor); position:relative; font-size:16px; isolation:isolate; line-height:1.48; text-align:center; text-decoration:none
}
.plates a::before { content:""; position:absolute; inset:0; background:linear-gradient(transparent,var(--tint)); z-index:-1;
  border-radius:50% 50% 0 0; opacity:0 }
.plates a:is(:hover,:focus-visible)::before { opacity:1 }
#body-wrap #post .plates a>img { width:min(96%,96px); aspect-ratio:1; height:auto; margin:0; object-fit:contain; background:none; box-shadow:none }
#body-wrap #post .plates a small { color:var(--muted); font:italic 14px/1.3 var(--book) }
#body-wrap #post .plates a>span { display:flex; align-items:center; gap:3px }
#body-wrap #post .plates a>span img { width:19px; height:19px; margin:0; box-shadow:none }
.illustrated #body-wrap #post :is(#types,#rainbow,#species) .empty { --companion:var(--field-log); --coast:var(--chen) }
.illustrated #body-wrap #post :is(#trend,#axes,#timing) .empty { --companion:var(--guide-bird); --coast:var(--chapter-image,var(--sprout)) }
.illustrated.notices { --companion:var(--guide-bird) }
.illustrated #body-wrap #post .report-data .notice-lead::after {
  background-image:var(--field-log),var(--sky-dust); background-size:contain,contain
}
#body-wrap #post .report-data .notice-grid tbody tr:is(:hover,:focus-within) { background:var(--tint) }
#body-wrap #post .report-data .replay .guided {
  filter:drop-shadow(0 1px 3px color-mix(in srgb,currentColor 40%,transparent))
}
#body-wrap #post .report-data .replay .braid:has(.guided) .thread:not(.guided) { opacity:.63 }
#body-wrap #post .report-data .replay .braid .thread.guided { opacity:1; z-index:3 }
#body-wrap #post .report-data .replay .lane.guided b { text-decoration:underline; text-underline-offset:4px }
@container (max-width:700px) {
  .plates>div { grid-template-columns:repeat(3,minmax(0,1fr)) }
  #body-wrap #post .report-data .plates a { font-size:14px }
  #body-wrap #post .plates a>img { width:min(95%,80px) }
}
@media (prefers-reduced-motion:no-preference) {
  .plates a::before,.plates a>img { transition:opacity .32s,translate .44s,rotate .44s,scale .44s cubic-bezier(.22,.74,.3,1.32) }
  .plates a:is(:hover,:focus-visible)>img { scale:1.12; translate:0 -6px; rotate:-5deg }
  .plates a:nth-child(even):is(:hover,:focus-visible)>img { rotate:5deg }
  .replay .thread { transition:opacity .4s }
  .book-tabs { position:relative }
  .book-tabs .tab-ink { position:absolute; height:2px; border-radius:3px; background:var(--accent-ink); pointer-events:none; bottom:0; left:0 }
  .book-tabs:has(.tab-ink) input[type=radio]+label::after { visibility:hidden }
}

)css"
R"css(

/* Illustrated navigation. A preview is fetched on intent, never on page load. */
#nav .nav-proof { display:none }
/* The scene covers a lightweight, per-section emblem on slow connections.
   Keep the caption readable if the publisher's image is unavailable. */
#nav #menus .site-page .nav-proof {
  isolation:isolate;overflow:hidden;
  --paper:linear-gradient(137deg,var(--high-air),var(--scene))
}
#nav #menus .site-page .nav-proof>.ico {
  position:absolute;z-index:-2;right:6%;top:14%;display:block;
  height:52px;width:52px;color:#fff;font-size:46px;opacity:.64;filter:none
}
#nav #menus .site-page .nav-proof:before {
  content:"";position:absolute;inset:0;z-index:-1;
  background:linear-gradient(transparent 5%,#111d3633 41%,#08132bf0 100%),var(--proof) center 38%/cover
}
@media(min-width:986px) and (hover:hover) {
  #page-header #nav #menus .menus_item { position:relative; overflow:visible }
  #page-header #nav #menus .menus_item:has(.site-page:is(:hover,:focus-visible)) { z-index:5 }
  #page-header #nav #menus .site-page { position:relative; overflow:visible }
  #page-header #nav #menus .site-page:is(:hover,:focus-visible) .nav-proof {
    pointer-events:none; position:absolute; display:flex; align-items:flex-end; justify-content:flex-start;
    padding:11px 14px; inset:calc(100% + 13px) auto auto 50%; translate:-50% 0; width:230px; height:128px;
    font:600 15px/1.5 var(--round); white-space:normal; color:#fff; text-shadow:0 1px 6px #101931;
    text-align:left; border-radius:5px 17px; box-shadow:0 14px 32px #0b19342b;
    background:var(--paper),#172844
  }
  @media(prefers-reduced-motion:no-preference) {
    #nav .nav-proof { transform-origin:top; animation:show-preview .48s .24s cubic-bezier(.18,.76,.24,1.12) backwards }
    @keyframes show-preview {
      0% { opacity:0; transform:perspective(540px) rotateX(-48deg) translateY(-12px) scale(.92); clip-path:inset(0 0 72%) }
      75% { clip-path:inset(0) }
    }
  }
}
/* Only contain fixed-size artwork. Article text, links and the page's
   scroll geometry stay in normal flow while the browser defers decoding. */
.home-center-cover,.home-center-item-icon,.recent-post-item .post_cover,.reels .still { content-visibility:auto }
#body-wrap .reels .reel .still { background:#263e62 }
#body-wrap .reels .reel .still::before {
  content:""; position:absolute; inset:0; z-index:-2; background:var(--winter) center/cover
}
#body-wrap .reels .reel:nth-child(even) .still::before { background-image:var(--chen) }
#body-wrap .reels .reel:nth-child(3n) .still::before { background-image:var(--sprout) }
#body-wrap .reels .reel .still img.missing { display:none }
#body-wrap .reels .reel:nth-child(3n+1) .still:has(.missing)::before { background-image:var(--chapter-image,var(--winter)) }
#body-wrap #home .recent-post-item:is(:hover,:focus-within) .article-title { color:var(--accent-ink) }
#home .post-trace>div:has(>:nth-child(8)) { overscroll-behavior-inline:contain }
#body-wrap #home .post-trace { display:flex; align-items:center; gap:12px; width:100%; color:var(--efu-secondtext);
  margin:-3px 0; font:500 14px/1.4 var(--round) }
#home .post-trace>div { display:flex; gap:0; flex:1; min-width:0; align-items:stretch; position:relative; height:46px }
#home .post-trace>div::before { content:""; position:absolute; inset:9px 0; border-block:1px dotted var(--efu-card-border); pointer-events:none }
#body-wrap #home .post-trace>div>* { position:relative; flex:1; min-width:0; padding:0; height:100%; border-radius:3px }
#home .post-trace>div:has(>:nth-child(8)) { overflow-x:auto; scroll-snap-type:x proximity; scrollbar-width:thin; scrollbar-color:var(--efu-card-border) transparent; height:68px }
#body-wrap #home .post-trace>div:has(>:nth-child(8))>* {
  min-width:30px; scroll-snap-align:center; background:linear-gradient(var(--efu-card-border),var(--efu-card-border)) center 12%/1px 7% no-repeat
}
#body-wrap #home .post-trace>div:has(>:nth-child(8)) a::after {
  bottom:0; content:attr(data-date); display:block; position:absolute; left:50%; translate:-50%; color:var(--efu-secondtext);
  font:500 11px/1.2 var(--round); padding:0; background:none
}
#body-wrap #home .post-trace>div:has(>:nth-child(8)) a:is(:hover,:focus-visible)::after { color:var(--efu-main); font-weight:800 }
#home .post-trace a::before {
  content:""; position:absolute; left:50%; bottom:calc(20% + .6 * var(--v)); translate:-50% 50%; width:8px; height:8px;
  border-radius:40% 60% 42% 58%; rotate:45deg; background:color-mix(in srgb,var(--c),var(--efu-fontcolor) 40%);
  box-shadow:0 2px 4px color-mix(in srgb,var(--c),transparent 72%),0 0 0 3px var(--efu-card-bg)
}
#home .post-trace a:is(:hover,:focus-visible) { background:var(--tint) }
#home .post-trace a:is(:hover,:focus-visible)::before { background:var(--efu-main); scale:1.5; rotate:135deg }
#home .post-trace a:is(:hover,:focus-visible)::after {
  content:attr(aria-label); position:absolute; top:auto; bottom:100%; width:max-content; left:50%; translate:-50% 0;
  color:#fff; background:#102849ed; border-radius:6px; z-index:3; font:600 13px/1.4 var(--round); padding:6px 10px
}
#home .post-trace a:nth-child(-n+5):is(:hover,:focus-visible)::after { translate:-18% 0 }
#home .post-trace a:nth-last-child(-n+5):is(:hover,:focus-visible)::after { translate:-82% 0 }
#body-wrap #post .report-data .notice-grid :is(td,th).positions { width:34%; padding-inline:14px }
#body-wrap #post .report-data .notice-grid tr:has(.positions)>:first-child { width:28% }
.notice-grid .positions>div { display:flex; justify-content:space-between; align-items:center; position:relative; color:var(--efu-secondtext); font-size:12px }
.notice-grid td.positions>div { height:1px; background:repeating-linear-gradient(to right,var(--efu-secondtext) 0 1px,transparent 1px 5px) }
.notice-grid .positions i,.notice-grid:has(i+i) thead th:nth-child(n+3)::before {
  content:""; display:inline-block; width:9px; height:9px; border-radius:50%; background:var(--accent-ink);
  vertical-align:middle; margin-inline-end:6px; box-shadow:0 0 0 2px var(--efu-card-bg)
}
.notice-grid .positions i+i,.notice-grid:has(i+i) thead th:nth-child(4)::before { border-radius:1px; background:light-dark(#ad5a20,#ffc582); rotate:45deg }
.notice-grid .positions i { position:absolute; left:var(--x); margin:0; translate:-50% 0 }
.notice-grid .positions i:has(+i) { translate:-50% -6px }
.notice-grid .positions i+i { translate:-50% 6px }
.notice-grid tbody tr:hover .positions i { scale:1.33 }
#body-wrap #post .report-data .notice-usage>summary {
  min-height:44px; overflow-wrap:anywhere; font-variant-numeric:tabular-nums
}
#body-wrap #post .report-data .notice-usage[open]>summary {
  position:sticky; top:3px; z-index:3; background:var(--efu-card-bg); color:var(--accent-ink)
}
@container(max-width:605px) {
  /* Keep the three text columns and their native header associations.
     Put the shared scale underneath each row instead of hiding its marks. */
  #body-wrap #post .report-data .notice-grid tr:has(.positions) { position:relative }
  #body-wrap #post .report-data .notice-grid tr:has(.positions)>:first-child { width:43%; overflow-wrap:anywhere }
  #body-wrap #post .report-data .notice-grid tr:has(.positions)>:nth-child(3) { width:25% }
  #body-wrap #post .report-data .notice-grid tr:has(.positions)>:nth-child(4) { width:32% }
  #body-wrap #post .report-data .notice-grid tr:has(.positions)>:not(.positions) {
    padding:8px 3px 32px; vertical-align:middle; font-size:clamp(13px,3.9cqi,15px)
  }
  #body-wrap #post .report-data .notice-grid tr>.positions {
    position:absolute; display:block; inset:auto 0 0; width:auto; padding:12px 11px 17px; border:none
  }
  #body-wrap #post .report-data .notice-grid thead tr>.positions {
    padding:0 5px 6px; font-weight:500
  }
  .notice-grid th.positions>div::before {
    content:""; position:absolute; inset:auto 3.15em auto 1.1em; border-top:1px dotted currentColor; opacity:.45
  }
  .notice-grid:has(i+i) thead th:nth-child(n+3)::before { margin-inline-end:4px; width:7px; height:7px }
}
@media(prefers-reduced-motion:no-preference) {
  #home .post-trace a::before { transition:rotate .4s,scale .4s; animation:install-mark .56s calc(var(--turn) * 19ms) backwards }
  @keyframes install-mark { from { opacity:0; transform:translate(-4px,4px) rotate(-140deg) scale(.15) } }
  .notice-grid .positions i { transition:scale .32s; animation:arrive-mark .9s cubic-bezier(.2,.71,.24,1) backwards }
  .notice-grid .positions i+i { animation-delay:.08s }
  @keyframes arrive-mark { from { transform:perspective(180px) translateZ(-72px) rotateX(-67deg); opacity:0 } }
}

)css"
R"css(

#body-wrap .digit-roll { display:inline-block; perspective:300px; overflow:clip; vertical-align:bottom; white-space:pre }
#body-wrap .digit-roll>span { display:inline-block; transform-origin:50% 78% }
@media (prefers-reduced-motion:reduce) { #body-wrap .digit-roll>span { transform:none!important; opacity:1!important } }

)css"
R"css(

/* Shared-scale dot plot. Categories are discrete, never joined or stacked. */
#body-wrap #post .report-data .quantity {
  position:relative; isolation:isolate; margin:16px 0; padding:0; --q-cols:106px minmax(0,1fr) 107px;
  font:500 15px/1.5 var(--round); font-variant-numeric:tabular-nums; color:var(--efu-fontcolor);
}
.illustrated .quantity::before {
  content:""; position:absolute; pointer-events:none; z-index:-1; inset:0 0 auto; height:370px;
  background:var(--chapter-image,var(--chen)) center/cover; opacity:.055; mask-image:linear-gradient(transparent,#000 35%,#000 60%,transparent)
}
.quantity figcaption,.quantity .q-title { display:flex; align-items:baseline; flex-wrap:wrap; gap:3px 18px; justify-content:space-between }
#body-wrap #post .quantity figcaption b { font:700 21px/1.6 var(--round); color:var(--accent-ink) }
#body-wrap #post .quantity figcaption span,.quantity .q-title span,.quantity .q-axes { color:var(--efu-secondtext); font-size:14px }
#body-wrap #post .quantity input[type=radio]+label,.quantity .q-axes {
  display:grid; grid-template-columns:var(--q-cols); align-items:center; gap:0 16px; min-height:45px;
  margin:0; width:100%; padding:4px 9px; background:none; color:inherit; border:0; line-height:1.4; position:relative;
}
.quantity .q-axes { font-size:13px; margin-top:12px; border-bottom:1px solid var(--cut) }
.quantity .q-axes div { position:relative; margin:0 9px }
.quantity .q-axes small { font-size:inherit; position:absolute; top:50%; translate:-50% -50%; white-space:nowrap }
.quantity .q-axes span:last-child,.quantity label b { text-align:right }
.quantity label>span:first-child { font-weight:600; white-space:normal }
.quantity label>span:first-child::before { content:""; display:inline-block; width:8px; height:8px; rotate:45deg; margin-inline:2px 9px; background:var(--ink) }
#body-wrap #post .quantity input[type=radio]:checked+label,#body-wrap #post .quantity input[type=radio]+label:hover {
  background:color-mix(in srgb,var(--ink) 8%,transparent); border-radius:6px
}
.quantity .q-dots { height:1px; margin-inline:9px; background:repeating-linear-gradient(to right,var(--efu-secondtext) 0 1px,transparent 1px 6px); position:relative }
.quantity .q-dots i {
  position:absolute; top:50%; translate:-50% -50%; width:var(--diameter); height:var(--diameter);
  border-radius:47% 55% 48% 42%; rotate:45deg; color:color-mix(in srgb,var(--ink) 73%,var(--efu-fontcolor));
  background:linear-gradient(115deg,color-mix(in srgb,currentColor 40%,white),currentColor 38%,color-mix(in srgb,currentColor 87%,#283445));
  box-shadow:1px 2px 2px color-mix(in srgb,var(--ink) 22%,transparent),0 0 0 1px var(--efu-card-bg);
}
.quantity .q-dots i:hover { outline:2px solid currentColor; outline-offset:3px; z-index:2 }
.quantity input:focus-visible+label { outline:2px solid var(--accent-ink); outline-offset:2px }
.quantity .q-detail { display:none; margin-top:12px }
.quantity #q-kind-0:checked~.q-detail[data-kind="0"],
.quantity #q-kind-1:checked~.q-detail[data-kind="1"],
.quantity #q-kind-2:checked~.q-detail[data-kind="2"],
.quantity #q-kind-3:checked~.q-detail[data-kind="3"],
.quantity #q-kind-4:checked~.q-detail[data-kind="4"],
.quantity #q-kind-5:checked~.q-detail[data-kind="5"],
.quantity #q-kind-6:checked~.q-detail[data-kind="6"] { display:block }
.quantity .q-title { padding:8px 0 12px; border-bottom:1px solid var(--cut) }
.quantity .q-title strong { font-weight:700; font-size:17px }
#body-wrap #post .quantity dl { display:grid; grid-template-columns:repeat(auto-fit,minmax(min(100%,175px),1fr)); margin:0; padding:0; gap:0 20px; max-height:430px; overflow:auto }
#body-wrap #post .quantity dl>div { align-items:baseline; justify-content:space-between; gap:2px 8px; padding:9px 0; border-bottom:1px solid var(--cut) }
#body-wrap #post .quantity dl>div { display:flex; flex-wrap:wrap }
#body-wrap #post .quantity :is(dt,dd) { padding:0; margin:0; font:500 14px/1.5 var(--round); color:inherit }
#body-wrap #post .quantity dd { display:flex; flex:1; justify-content:flex-end; gap:10px }
#body-wrap #post .quantity dd span { font-size:13px; min-width:4.15em; text-align:right; color:var(--efu-secondtext) }
@container(max-width:580px) {
  #body-wrap #post .report-data .quantity { --q-cols:70px minmax(0,1fr) 62px; font-size:13px }
  #body-wrap #post .quantity input[type=radio]+label,.quantity .q-axes { gap:9px; padding-inline:2px }
  .quantity .q-axes { font-size:11px }
  .quantity .q-dots i { width:calc(var(--diameter)*.64); height:calc(var(--diameter)*.64) }
  .quantity label>span:first-child::before { margin-inline:1px 5px; width:6px; height:6px }
}
@media(prefers-reduced-motion:no-preference) {
  .quantity .q-dots i { transition:scale .34s,rotate .4s }
  .quantity label:is(:hover,:focus-within) i { rotate:135deg }
  .quantity :checked+label .q-dots i { animation:pick-spring .55s }
  .quantity .q-detail { animation:quantity-page .4s ease-out }
  @keyframes quantity-page { from { opacity:.5; translate:0 9px; clip-path:inset(0 0 60%) } to { clip-path:inset(0) } }
}

)css"
R"css(

#body-wrap #post .quantity .q-scale { display:block; color:var(--efu-secondtext); margin:6px 0 9px; font-size:13px; text-align:center }
.quantity:has(.q-scale) .q-dots::before { content:""; position:absolute; left:54%; top:-22px; height:45px; border-left:1px dashed var(--efu-card-border) }
#body-wrap #post .quantity .q-detail dl { scrollbar-gutter:stable; grid-template-columns:repeat(auto-fit,minmax(min(100%,178px),1fr)) }
@container(max-width:570px) {
  .quantity .q-minor { display:none }
  #body-wrap #post .quantity .q-detail dl { grid-template-columns:repeat(2,minmax(0,1fr)); gap:0 15px; max-height:390px }
  #body-wrap #post .quantity .q-detail dl>div { padding-block:8px; justify-content:space-between; align-items:center }
  #body-wrap #post .quantity .q-detail dl :is(dt,dd) { font-size:13px; line-height:1.35 }
  #body-wrap #post .quantity .q-detail dd { display:flex; flex-wrap:wrap; gap:2px 7px }
  #body-wrap #post .quantity .q-detail dd span { font-size:12px; min-width:0 }
  .quantity .q-axes small:last-child { translate:-80% -50% }
}
@container(max-width:375px) {
  #body-wrap #post .quantity .q-detail dl { grid-template-columns:minmax(0,1fr); max-height:440px }
  #body-wrap #post .quantity .q-detail dl dd span { min-width:4.6em }
  .quantity .q-axes small:last-child { translate:-62% -50% }
  .quantity .q-dots i { width:calc(var(--diameter)*.52); height:calc(var(--diameter)*.52) }
}

)css"
R"css(

/* Reading and navigation. The hit targets and the original type stay in place. */
#aside-content #card-toc .chapters a { position:relative }
#aside-content #card-toc .chapters a.reading { box-shadow:none }
#aside-content #card-toc .chapters a.reading::after {
  content:""; position:absolute; inset:8px auto 8px 0; width:3px; border-radius:3px;
  background:linear-gradient(var(--accent-ink),color-mix(in srgb,var(--accent-ink),#f4dba0 60%),var(--accent-ink));
  box-shadow:0 1px 8px color-mix(in srgb,var(--accent-ink) 27%,transparent)
}
.illustrated .chapter-copy::before {
  opacity:.48; background-position:78% center;
  mask-image:linear-gradient(98deg,transparent 5%,#0005 31%,#000 72%,transparent)
}
@media (prefers-reduced-motion:no-preference) {
  @supports (animation-timeline:scroll()) and (background-clip:text) {
    #body-wrap .chapter-copy h1 {
      animation:headline-in .85s cubic-bezier(.18,.74,.18,1) both,title-sheen 2.4s .48s both,fold-heading linear both;
      animation-timeline:auto,auto,scroll(root block);
      animation-range:normal,normal,0 300px;
      transform-origin:left center
    }
    @keyframes fold-heading { to { scale:.84; translate:0 -9px } }
  }
  @media (max-width:985px) {
    /* Only the light opens from the menu button. Even the first tap goes
       to the link at its final position, including during a slow first paint. */
    #page-header #nav #nav-toggle:checked~#menus::before {
      content:""; position:absolute; inset:0; z-index:-1; pointer-events:none; border-radius:inherit;
      background:linear-gradient(210deg,var(--tint),transparent 60%,var(--tint));
      transform-origin:calc(100% - 25px) 0; animation:unfurl-menu .46s cubic-bezier(.2,.84,.26,1) both
    }
    #nav-toggle:checked~.menu-shade { animation:menu-veil .3s ease-out }
    #nav-toggle:checked~#menus .menus_item { animation:none; --arrival:40ms }
    #nav-toggle:checked~#menus .menus_item:nth-child(3n + 1) { --arrival:80ms }
    #nav-toggle:checked~#menus .menus_item:nth-child(n + 4) { --arrival:120ms }
    #nav-toggle:checked~#menus .menus_item:nth-child(n+7) { --arrival:160ms }
    #nav-toggle:checked~#menus .menus_item .ico { animation:menu-item-in .4s var(--arrival) var(--ease) backwards }
    @keyframes menu-veil { from { opacity:0 } }
    @keyframes unfurl-menu {
      from { opacity:.8; scale:.86 .54; clip-path:inset(0 0 65% 68% round 28px) }
      to { opacity:.5; scale:1; clip-path:inset(0 round 18px) }
    }
    @keyframes menu-item-in { from { opacity:.3; translate:8px -4px; rotate:12deg } }
  }
  #body-wrap .landscape.lit .painting { transform:translate(var(--pull-x),var(--pull-y)) }
  #body-wrap .notice-lead.lit::after { translate:var(--pull-x) var(--pull-y) }
  #body-wrap .notice-lead::after { transition:translate .6s var(--ease) }
  #body-wrap .metric img { transition:translate .32s var(--ease) }
  #body-wrap .metric.lit img { translate:var(--pull-x) var(--pull-y) }
  #body-wrap #post .ledger :checked+label[for=bookmarks] { animation:pick-spring .38s var(--ease) }
}

/* Bounded, non-interactive light. The canvas itself is painted only on a
   viewport or geometry change. No full-window layer or pointer history. */
.pointer-glint,.bookmark-star,#body-wrap #post .seam-light {
  display:block; position:fixed; width:16px; height:16px; inset:0 auto auto 0; margin:0;
  color:#f8d596; filter:drop-shadow(0 0 3px currentColor); z-index:1000; pointer-events:none;
  user-select:none; overflow:visible
}
.pointer-glint { margin:7px 0 0 11px; width:12px; height:12px; color:light-dark(#3877ab,#f6d890) }
.bookmark-star { margin:-8px 0 0 -8px }
#body-wrap #post .seam-light { position:absolute; margin:-7px 0 0 -7px; width:14px; height:14px; z-index:2 }
.pointer-glint::before,.bookmark-star::before,#body-wrap #post .seam-light::before {
  content:""; position:absolute; inset:0; background:radial-gradient(#fff 14%,currentColor 42%,transparent);
  clip-path:polygon(50% 0,60% 37%,100% 50%,60% 60%,50% 100%,40% 60%,0 50%,40% 37%)
}
.pointer-glint::after,.bookmark-star::after {
  content:""; position:absolute; inset:3px -5px auto auto; width:3px; height:3px; background:currentColor;
  rotate:45deg; box-shadow:4px 4px 0 -1px currentColor
}
@media(prefers-reduced-motion:reduce),(forced-colors:active),print {
  .pointer-glint,.bookmark-star,#body-wrap #post .seam-light { display:none }
}

/* Stop the real animated descendants, including the sibling of the cover
   artwork, the home carousel and its matching five-item list. */
.settled :is(.painting,.stardust i,.trails i,.tide i,.chapter-art #post-cover),
.resting :is(.painting,.stardust i,.trails i,.tide i,.to-story .ico,.descend .ico,.film-link span,.slides .slide,
  .home-center-banner-item,.home-center-title,.home-center-item,.metric img,.card-content .avatar,
  .thread em,.water em,.chapter-art #post-cover,.projection,.moment),
.resting :is(.region,.peak i,.thread em,.water em,.braid label)::before,
.resting :is(.thread em,.water em,.water,.filmstrip label)::after,
.region.resting::before { animation-play-state:paused!important }
@media(prefers-reduced-motion:no-preference) {
  #body-wrap .metric img,#body-wrap #aside-content .card-info .card-content .avatar,
  #body-wrap :is(.to-story .ico,.descend .ico,.film-link span),#body-wrap .region::before,
  #body-wrap .current .peak i::before { animation-iteration-count:2 }
  #body-wrap .current.painted .water em::after { animation:none }
  #body-wrap .current [data-point]:hover i::before { animation-iteration-count:2 }
}
@media(scripting:none) and (prefers-reduced-motion:no-preference) {
  .stardust i,.trails i,.tide i,.water em::after { animation-iteration-count:1 }
  .painting { animation-iteration-count:1,1; animation-fill-mode:none,forwards }
}

)css"
R"css(

/* The same date or quantity can be seen in a ridge, a replay and the
   printed ledger. A cue never changes a radio or a saved selection. */
#body-wrap #post .report-data .replay .thread b { color:inherit }
#body-wrap #post .report-data .replay .lane i::after {
  background:linear-gradient(135deg,#fffae4,var(--tone) 54%,color-mix(in srgb,var(--tone) 55%,#152850));
  box-shadow:1px 2px 4px color-mix(in srgb,var(--tone) 40%,transparent)
}
#body-wrap #post .report-data .replay .lane.guided {
  filter:none; background:linear-gradient(90deg,transparent 4%,color-mix(in srgb,var(--tone) 9%,transparent) 72%,transparent)
}
#body-wrap #post .replay .lane.guided span { font-weight:700 }
#body-wrap #post .replay .lane.guided i::after { scale:1.22 }
.replay .braid label.traced span,.replay .filmstrip label.traced {
  color:var(--accent-ink); text-decoration:underline; text-underline-offset:4px
}
.replay .braid label.traced::after {
  content:""; position:absolute; inset:0 auto 0 50%; width:1px; pointer-events:none;
  background:linear-gradient(transparent,var(--accent-ink),transparent)
}
#body-wrap #post .report-data .hour-chart [data-point].traced { z-index:4 }
#body-wrap #post .report-data .ledger tr.traced>*,#body-wrap #post .report-data .hour-plot li.traced,
#body-wrap #post .quantity dl>div.traced { background:var(--tint); color:var(--accent-ink) }
#body-wrap #post .report-data .hour-chart [data-point].traced i {
  background:var(--accent-ink); border-color:var(--efu-card-bg); scale:1.56;
  box-shadow:0 0 0 1px var(--crest),0 0 9px var(--skyline)
}
.quantity .q-dots.separated { height:36px; background-size:100% 1px; background-position:center; background-repeat:no-repeat }
.quantity:has(.q-scale) .q-dots.separated::before { top:-4px }
.quantity .q-dots.separated i { top:calc(50% + var(--nest,0px)); pointer-events:none }
.quantity .q-dots.separated i.traced {
  z-index:2; scale:1.46; box-shadow:0 0 0 1px var(--efu-card-bg),0 0 0 2px currentColor,0 3px 6px #1d2d5733
}
.quantity .q-dots:has(.traced) i:not(.traced) { opacity:.47 }
#body-wrap #post .quantity figcaption span[data-probe] { color:transparent; position:relative }
#body-wrap #post .quantity figcaption span[data-probe]::after {
  content:attr(data-probe); position:absolute; inset:0; pointer-events:none; text-align:end;
  color:var(--accent-ink); font-weight:700; font-variant-numeric:tabular-nums
}
@media(prefers-reduced-motion:no-preference) {
  .replay .lane i::after,.quantity .q-dots.separated i { transition:scale .22s var(--ease),opacity .2s,rotate .35s }
  #body-wrap #post .quantity figcaption span[data-probe]::after { animation:show-note .22s var(--ease) both }
  @keyframes show-note { from { opacity:.4; transform:translateY(5px) } }
}
@container(max-width:580px) {
  #body-wrap #post .quantity figcaption span[data-probe]::after { text-align:start }
}
@media(forced-colors:active),print {
  #body-wrap #post .quantity figcaption span[data-probe] { color:inherit }
  #body-wrap #post .quantity figcaption span[data-probe]::after { content:none }
}

)css"
R"css(

/* Keep the sample and the explanatory notes apart, even on a single line. */
#body-wrap #post .report-data .readings {
  display:flex; flex-wrap:wrap; align-items:baseline; gap:5px 18px; margin-block:13px;
  line-height:1.55; font-size:15px; color:var(--efu-secondtext); font-variant-numeric:tabular-nums
}
#body-wrap #post .report-data .readings span:first-child { color:var(--efu-fontcolor); font-weight:650 }
#body-wrap #post .report-data .readings b { color:var(--accent-ink) }
#body-wrap #post .report-data .grades>div { column-gap:10px }
#body-wrap #post .report-data :is(.grades,.tiers,.trait,.pair-entry,.draw-lists) .locator {
  color:color-mix(in srgb,var(--efu-secondtext),transparent 40%)
}
#body-wrap #post .report-data .locator>* {
  background:linear-gradient(145deg,#f7fcfc,var(--accent-ink) 48%,light-dark(#103b54,#3476a3));
  box-shadow:2px 2px 3px #10355724
}
#body-wrap #post .report-data .tiers>div {
  border:0; border-radius:4px 14px; background:linear-gradient(136deg,var(--tint),transparent);
  box-shadow:inset 0 1px var(--efu-card-border)
}
#body-wrap #post .report-data :is(.grades,.tiers)>div:hover .locator>* { scale:1.28 }
#body-wrap #post .report-data .heat .level {
  --depth:calc(1px + var(--strength) * 8px);
  color:light-dark(#173957,#daeaff); border-radius:3px 10px;
  background-image:linear-gradient(158deg,#ffffff18,transparent 56%,#0d679a0d);
  box-shadow:inset 0 1px #fff2,0 var(--depth) rgb(23 112 162 / calc(.05 + var(--strength) * .53)),
    0 calc(var(--depth) + 3px) 8px -5px #15365728
}
#body-wrap #post .report-data .heat .level.peak { outline:2px solid light-dark(#246990,#89d2fc); outline-offset:-2px }
#body-wrap #post .report-data .heat .level.traced {
  color:var(--efu-fontcolor); background-image:linear-gradient(150deg,#ffe29e3b,transparent);
  box-shadow:inset 0 -3px light-dark(#b66d27,#efbc7e),0 6px 9px -5px #1b497d75
}
#body-wrap #post #axes .heat .level.traced b { color:light-dark(#7e450b,#ffda9c) }
#body-wrap #post #axes .heat .row:has(.level:hover)>b { color:var(--accent-ink); text-decoration:underline; text-underline-offset:4px }
#body-wrap #post #axes details tr.traced>*,#body-wrap #post .notice-days details p.traced {
  color:var(--accent-ink); background:var(--tint)
}
#body-wrap #post #axes details tr:focus-visible { outline:2px solid var(--accent-ink); outline-offset:-2px }
@container(min-width:670px) {
  #body-wrap #post #axes .daily table { display:table; table-layout:auto }
  #body-wrap #post #axes .daily table thead {
    display:table-header-group; position:static; width:auto; overflow:visible; clip-path:none; white-space:normal
  }
  #body-wrap #post #axes .daily table tbody { display:table-row-group }
  #body-wrap #post #axes .daily table tr { display:table-row }
  #body-wrap #post #axes .daily table :is(th,td) {
    width:auto; padding:9px 5px; text-align:right; font-size:14px; font-variant-numeric:tabular-nums
  }
  #body-wrap #post #axes .daily table th:first-child { text-align:left }
  #body-wrap #post #axes .daily table td::before { content:none }
}
@container(max-width:669px) {
  #body-wrap #post #axes .daily table tr { grid-template-columns:repeat(3,minmax(0,1fr)); gap:0 5px }
  #body-wrap #post #axes .daily table tbody th { padding:6px; font-weight:700; background:var(--tint) }
  #body-wrap #post #axes .daily table tbody td { padding:5px; overflow-wrap:anywhere; font-variant-numeric:tabular-nums }
}
#body-wrap #post .report-data .current:not(:has(>span:nth-of-type(8)))>span[data-point]:nth-of-type(-n+4):is(:hover,.traced)::after {
  left:0; right:auto; translate:0 -100%
}
@container(max-width:605px) {
  #body-wrap #post .report-data .heat .row { row-gap:7px }
  #body-wrap #post .report-data .heat .level { min-height:42px }
  #body-wrap #post .report-data .readings { column-gap:12px; font-size:14px }
}
@media(prefers-reduced-motion:no-preference) {
  #body-wrap #post .report-data .heat .level,.report-data .locator>* {
    transition:transform .3s var(--ease),scale .3s var(--ease),box-shadow .25s
  }
  #body-wrap #post .report-data .heat .level.traced { transform:perspective(320px) rotateX(4deg) translateY(-2px) }
}

)css"
R"css(

/* Portraits tilt independently of the printed captions. A reflection
   stays below the text and belongs only to the active card. */
#body-wrap #post .report-data .egg-tile {
  position:relative; border-radius:5px 19px;
  background:linear-gradient(127deg,var(--tint),transparent 85%),var(--efu-card-bg);
  padding:17px; border-color:var(--efu-card-border); text-decoration:none
}
#body-wrap #post .report-data .egg-tile strong { line-height:1.5; color:var(--efu-fontcolor); font-size:17px }
#body-wrap #post .report-data .egg-tile .fledglings { gap:5px; margin-block:3px }
#body-wrap #post .report-data .fledglings>span {
  width:44px; height:44px; background:radial-gradient(ellipse at 50% 80%,var(--efu-card-border),transparent 69%)
}
#body-wrap #post .report-data .fledglings img {
  margin:0; width:43px; height:43px; box-shadow:none; background:none; object-fit:contain
}
#body-wrap #post .report-data .egg-tile .yield { font-size:14px; color:var(--accent-ink) }
#body-wrap #post :is(.atlas-card,.atlas-focus,.egg-tile) { position:relative; isolation:isolate }
#body-wrap #post :is(.atlas-card,.egg-tile):is(:hover,:focus-visible,[aria-current]) {
  border-color:var(--accent-ink); box-shadow:0 11px 21px -12px color-mix(in srgb,var(--accent-ink),transparent 58%)
}
#body-wrap #post :is(.atlas-path,.weekly-list) a { overflow-wrap:anywhere }
#body-wrap #post .talent-lines li:is(:hover,:focus-within) {
  background:linear-gradient(95deg,transparent,color-mix(in srgb,var(--trait-tint,var(--accent-ink)) 9%,transparent),transparent)
}
#body-wrap #post .talent-lines li:is(:hover,:focus-within) .talent-score { color:var(--accent-ink) }
#body-wrap #post .atlas-skill[open] summary { color:var(--accent-ink) }
@media(prefers-reduced-motion:no-preference) {
  #body-wrap #post :is(.atlas-card,.egg-tile,.atlas-focus):is(.lit,:focus-visible)::after {
    content:""; position:absolute; inset:0; z-index:-1; pointer-events:none; border-radius:inherit;
    background:radial-gradient(ellipse 145px 98px at var(--mx,44%) var(--my,20%),
      #ffe3a924,transparent 96%),linear-gradient(104deg,transparent 36%,#78bee61f,#ffedc920 53%,transparent 65%)
      calc(100% - var(--mx,45%)) 0/240% 100%;
    animation:foil-in .24s ease-out backwards
  }
  @keyframes foil-in { from { opacity:0 } }
  #body-wrap #post :is(.egg-tile,.atlas-card,.atlas-focus,.atlas-path,.weekly-list,.draw-atlas) img {
    transition:transform .46s var(--ease),filter .42s; transform-origin:50% 82%
  }
  #body-wrap #post :is(.atlas-card,.egg-tile,.atlas-focus):is(.lit,:focus-visible) img,
  #body-wrap #post :is(.atlas-path,.weekly-list,.draw-atlas) a:is(:hover,:focus-visible) img {
    transform:perspective(460px) rotateX(var(--rx,0deg)) rotateY(var(--ry,-6deg)) translate3d(var(--pull-x,0px),-2px,36px);
    filter:drop-shadow(0 6px 5px #1728472c)
  }
  #body-wrap #post .egg-tile .fledglings span:nth-child(2n) img { transition-delay:55ms }
  #body-wrap #post .egg-tile .fledglings span:nth-child(3n) img { transition-delay:110ms }
  #body-wrap #post .atlas-path a:is(:hover,:focus-visible)+a img,
  #body-wrap #post .atlas-path a:has(+a:is(:hover,:focus-visible)) img { transform:translateY(-2px) scale(1.03) }
  #body-wrap #post .talent-lines li:is(:hover,:focus-within) .talent-axis::after {
    animation:gem-turn .54s var(--ease) backwards
  }
  @keyframes gem-turn { from { transform:perspective(80px) rotateY(-85deg) } }
  #nav .nav-proof::after {
    content:""; position:absolute; inset:0; border-radius:inherit; pointer-events:none;
    background:linear-gradient(108deg,transparent 41%,#ffeac635,#dff3ff14 56%,transparent 65%) 125% 0/300% 100%;
    animation:nav-grazing .84s .36s var(--ease) both
  }
  @keyframes nav-grazing { to { background-position:-25% 0 } }
}
@supports(animation-timeline:scroll(self inline)) {
  @media(prefers-reduced-motion:no-preference) {
    #home .post-trace>div:has(>:nth-child(8)):not(:focus-within) {
      mask:linear-gradient(90deg,transparent,#000 17px calc(100% - 17px),transparent);
      mask-size:calc(100% + 17px) 100%;
      animation:date-edge linear both; animation-timeline:scroll(self inline)
    }
    @keyframes date-edge {
      from { mask-position:100% 0 }
      12%,88% { mask-position:50% 0 }
      to { mask-position:0 0 }
    }
  }
}

)css"
R"css(
body :is(.dock,.rise){--accent-ink:light-dark(#205c62,#a8dddf);--wash:color-mix(in srgb,var(--accent-ink) 13%,var(--efu-card-bg));--rule:var(--efu-card-border)}

/* Keep the four edges of an active touch target fixed. Only its ink moves. */
body .dock .quick-find{display:none}
body .dock details>div{isolation:isolate;display:grid;grid-template-columns:repeat(5,minmax(0,1fr));gap:0;padding:0;background:var(--glass);border:1px solid var(--rule);border-radius:1.6rem;backdrop-filter:blur(17px);width:410px;height:65px;--tab:2}
body .dock details>div a{box-sizing:border-box;position:relative;display:grid;gap:3px;justify-items:center;width:100%;min-width:0;padding:8px 0 6px;line-height:1.2;align-content:center;align-items:center;font-size:12px;font-weight:620;color:var(--efu-fontcolor);border:0;border-radius:1.5em;text-decoration:none;background:transparent}
body .dock details>div a .ico{font-size:17px;width:1.25em;height:1.25em;display:grid;place-items:center;border-radius:50%;transition:background-color .28s,color .28s}
body .dock details>div a:focus-visible{outline-offset:-2px}
body .dock details>div a:is([aria-current],:focus-visible,:hover){color:var(--accent-ink)}
body .dock details>div a[aria-current] .ico{color:var(--efu-card-bg);background:var(--accent-ink);box-shadow:0 0 0 2px var(--accent-ink);font-size:14px}
body .dock details>div a[aria-current] span{font-weight:800}
body .dock details>div a:active{color:var(--accent-ink)}
body .dock details>div:has(a:first-child[aria-current]){--tab:0}
body .dock details>div:has(a:nth-child(2)[aria-current]){--tab:1}
body .dock details>div:has(a:nth-child(4)[aria-current]){--tab:3}
body .dock details>div:has(a:nth-child(5)[aria-current]){--tab:4}
body .dock details>div:has(a:nth-child(1):is(:hover,:focus-visible)){--tab:0}
body .dock details>div:has(a:nth-child(2):is(:hover,:focus-visible)){--tab:1}
body .dock details>div:has(a:nth-child(3):is(:hover,:focus-visible)){--tab:2}
body .dock details>div:has(a:nth-child(4):is(:hover,:focus-visible)){--tab:3}
body .dock details>div:has(a:nth-child(5):is(:hover,:focus-visible)){--tab:4}
body .dock details>div::before,body .dock details>div::after{position:absolute;content:"";inset:4px auto 4px 0;width:20%;translate:calc(var(--tab)*100%) 0;background:var(--wash);scale:.93 1;border-radius:1.4em;pointer-events:none;z-index:-1;opacity:0}
body .dock details>div::after{background:radial-gradient(circle 2.15px,var(--accent-ink) 91%,transparent);height:6px;inset:auto auto 3px 0}
body .dock details>div:has(a:is([aria-current],:hover,:focus-visible))::before,body .dock details>div:has(a:is([aria-current],:hover,:focus-visible))::after{opacity:1}
@media(max-width:1260px){
 html{scroll-padding-bottom:calc(79px + env(safe-area-inset-bottom))}
 body #footer{padding-bottom:calc(86px + env(safe-area-inset-bottom))}
 body .dock{display:grid;grid-template-columns:1fr .78fr 1fr;align-items:center;place-items:center;position:fixed;bottom:max(8px,env(safe-area-inset-bottom));width:min(440px,calc(100vw - 20px));margin:auto;height:53px;left:0;right:0;isolation:isolate;border-radius:1.65rem;backdrop-filter:blur(16px) saturate(1.2);background:var(--glass);border:1px solid var(--rule);box-shadow:0 5px 24px #12294325;padding:0 3px}
 body .rise,body .dock summary,body .dock .quick-find{display:flex;min-height:44px;align-items:center;justify-content:center;font:650 14px/1 var(--round);gap:5px;padding:0 .38em;background:none;border:0;box-shadow:none;color:var(--efu-fontcolor);cursor:pointer;border-radius:1.55em;white-space:nowrap}
 body .dock .quick-find{grid-column:2;min-width:65px}
 body .dock .quick-find .ico{width:18px;height:18px}
 body .rise{position:fixed;bottom:calc(4.5px + max(8px,env(safe-area-inset-bottom)));right:max(14px,calc(50vw - 211px));width:min(142px,calc(35vw - 9px));height:44px}
 body .dock details{position:static}
 body .dock details>div{bottom:calc(100% + 7px);left:0;right:0;width:100%;max-width:none;border-radius:1.48rem;height:66px;box-shadow:0 7px 25px #0c254028}
 body .dock details>div a{letter-spacing:0;font-size:clamp(10px,3.1vw,13px)}
 body :is(.rise,.dock summary,.dock .quick-find):is(:hover,:focus-visible,:active){background:var(--wash);color:var(--accent-ink)}
}
@media(max-width:360px){
 body .rise,body .dock summary,body .dock .quick-find{font-size:12px;gap:4px}
}

@media screen and (prefers-reduced-motion:no-preference){
 body .dock details>div:before{transition:opacity .18s,translate .39s cubic-bezier(.2,.9,.3,1.08)}
 body .dock details>div:after{transition:opacity .16s,translate .3s .05s var(--ease)}
 body .dock details[open] a[aria-current] span{animation:dock-caption .36s var(--ease) .12s both}
 body .dock details[open] a[aria-current] .ico{animation:icon-spring .56s var(--ease)}
 @keyframes dock-caption{from{clip-path:inset(0 45%);opacity:.3}to{clip-path:inset(0);opacity:1}}
 #body-wrap #page-header #nav.reading-nav{
    position:fixed;top:-96px;left:0;right:0;width:100%;height:60px;
    background:color-mix(in srgb,var(--glass) 95%,var(--efu-main));color:var(--efu-fontcolor);
    backdrop-filter:blur(17px);box-shadow:0 5px 23px #081c3321;z-index:98;transition:top .26s var(--ease)}
 #body-wrap #page-header #nav.reading-nav:is(.recalled,:has(:focus-visible,details[open],#nav-toggle:checked)){top:0}
 #body-wrap #page-header #nav.reading-nav :is(a,.site-page,.utilities,summary,label,#site-name){color:var(--efu-fontcolor);text-shadow:none}
 #body-wrap #page-header #nav.reading-nav .site-page[aria-current]{background:var(--tint);color:var(--accent-ink)}
 #body-wrap #page-header #nav.reading-nav img.game-menu{filter:brightness(.62) saturate(1.3)}
 #body-wrap #page-header #nav.reading-nav .site-page:is(:focus-visible,:hover){color:var(--accent-ink);background:var(--tint)}
}
@media(min-width:1261px) and (prefers-reduced-motion:no-preference){
 body .dock details[open]>div{animation:tool-aside .38s var(--ease) both}
 @keyframes tool-aside{from{translate:12% 0;opacity:0;scale:.93}to{translate:0 0;opacity:1;scale:1}}
}
@media print{body .dock,body .rise{display:none}}
)css"
R"css(
/* Keep a stable seven-day strip and a single compact date header. */
#body-wrap #post .replay .dateline {
  cursor:pointer; text-align:left; position:relative; margin:0; width:100%; min-width:0
}
#body-wrap #post .replay .dateline>span {
  display:inline-flex; align-items:center; gap:9px; width:max-content; font:550 13px/1.5 var(--round); color:#fff;
  margin-top:auto; text-shadow:0 1px 5px #07102c
}
.replay .dateline>span::after {
  content:""; width:7px; height:7px; border:solid currentColor; border-width:0 2px 2px 0;
  rotate:45deg; translate:0 -2px
}
.replay #breakdown:checked~.play-field .dateline>span::after { rotate:225deg; translate:0 2px }
.replay #breakdown:focus-visible~.play-field .dateline { outline:2px solid var(--accent-ink); outline-offset:3px }
#body-wrap #post .replay .dateline:hover>span { text-decoration:underline; text-underline-offset:3px }
#body-wrap #post .replay #breakdown:not(:checked)~.play-field .moment {
  grid-template-columns:minmax(0,1fr); gap:0
}
#body-wrap #post .replay #breakdown:not(:checked)~.play-field .dateline {
  flex-flow:row wrap; align-items:baseline; justify-content:flex-start; gap:5px 15px; padding:14px 18px; min-height:0
}
#body-wrap #post .replay #breakdown:not(:checked)~.play-field .dateline>span { margin-left:auto }
.replay #breakdown:not(:checked)~.play-field .lanes { height:0; visibility:hidden; overflow:hidden; opacity:0 }
#body-wrap #post .replay .filmstrip label[for^=still] {
  gap:0; font-variant-numeric:tabular-nums; flex:1 1 0; padding-inline:0; min-width:46px; max-width:82px
}
.replay .filmstrip label[for^=still] i { font-style:normal }
.replay .filmstrip label.in-frame { color:var(--accent-ink); background:var(--tint) }
@container(max-width:800px) {
  #body-wrap #post .replay .dateline>span { margin-top:0; margin-left:auto }
}
@container(max-width:680px) {
  #body-wrap #post .replay .filmstrip { gap:4px; justify-content:center; margin-top:8px }
  #body-wrap #post .replay .filmstrip::before { content:""; order:1; flex-basis:100% }
  #body-wrap #post .replay .filmstrip :is(button,label[for=hold]) { min-width:100px; height:41px }
  #body-wrap #post .replay .filmstrip label[for^=still] { order:2; font-size:13px; min-width:0; height:42px; border-radius:13px }
}
@container(max-width:401px) {
  #body-wrap #post .replay .filmstrip label[for^=still] { flex-direction:column; font:650 15px/1.24 var(--book) }
  #body-wrap #post .replay .filmstrip label[for^=still] span { font-size:10px; font-weight:450; opacity:.85 }
  .replay .filmstrip label[for^=still] i { display:none }
}
@media(prefers-reduced-motion:no-preference) {
  .replay .lanes { transition:height .38s var(--ease),opacity .3s,visibility .38s }
  .replay .dateline>span::after { transition:rotate .42s var(--ease),translate .33s }
  #body-wrap #post .replay .filmstrip label[for^=still] { transition:scale .26s var(--ease),background .2s,color .2s }
  #body-wrap #post .replay .filmstrip label[for^=still]:active {
    scale:1.11; z-index:2; background:var(--accent-ink); color:white
  }
  .replay .braid label:active::before { scale:1.18 1; visibility:visible; opacity:1 }
}
@media print {
  .replay #breakdown:not(:checked)~.play-field .lanes { height:calc(var(--rows) * var(--lane)); visibility:inherit; opacity:1 }
}
)css"
R"css(
/* Tints are sampled offline from the cover on this page. The photograph,
   not the tint, supplies the scene. Never tint the reader's text. */
#body-wrap.front { --high-air:#bcaaa8; --scene:#9a8f8e }
#body-wrap.front:has(#pool:checked),#body-wrap.front.second { --high-air:#63668b; --scene:#7c8fae }
#body-wrap.front:has(#tree:checked) { --high-air:#b59f74; --scene:#b6ae94 }
#body-wrap #page-header #nav.reading-nav {
  background:linear-gradient(100deg,color-mix(in srgb,var(--high-air) 14%,var(--glass)),var(--glass));
  border-bottom:1px solid color-mix(in srgb,var(--scene) 24%,transparent)
}
#body-wrap #page-header #nav:not(.reading-nav) .site-page[aria-current] {
  box-shadow:inset 0 -2px color-mix(in srgb,var(--high-air),#fff 50%);
  background:color-mix(in srgb,var(--high-air) 19%,transparent)
}
#body-wrap :is(.chapter-art .veil,.scenery .mist)::before {
  content:""; position:absolute; inset:-15% 0 auto auto; width:54%; height:75%;
  border-radius:51% 49% 62% 38%/52% 64% 36% 48%; opacity:.36; pointer-events:none;
  background:radial-gradient(ellipse at 52% 52%,color-mix(in srgb,var(--scene),#ffedbf 34%),transparent 68%);
  mix-blend-mode:soft-light
}
html[data-theme=dark] { --sky-luminance:.33 }
@media(prefers-color-scheme:dark) { html[data-theme=auto] { --sky-luminance:.33 } }
#body-wrap :is(.chapter-art .veil,.scenery .mist)::after {
  content:""; position:absolute; top:-28%; right:-5%; width:79%; height:84%; pointer-events:none;
  background:radial-gradient(ellipse at 48% 3%,transparent 44%,#e4f5e61f 52%,#9de1da6b 54%,transparent 60%),
    radial-gradient(ellipse at 43% 10%,transparent 39%,color-mix(in srgb,var(--high-air),#c4befc 59%) 62%,transparent 66%);
  mask-image:radial-gradient(ellipse,#000 12%,transparent 66%); opacity:var(--sky-luminance,.13);
  mix-blend-mode:screen; transform:rotate(-14deg)
}
@media(prefers-reduced-motion:no-preference) {
  #body-wrap :is(.chapter-art .veil,.scenery .mist)::after {
    animation:northern-air 11s ease-in-out alternate 2
  }
  #body-wrap :is(.chapter-art .veil,.scenery .mist)::before {
    animation:hillside-light 9s ease-in-out alternate 2
  }
  #body-wrap :is(.resting,.settled) :is(.veil,.mist)::before,
  #body-wrap :is(.resting,.settled) :is(.veil,.mist)::after { animation-play-state:paused }
  @keyframes northern-air { to { transform:translate(-24%,10%) rotate(3deg) skewX(12deg) scale(1.14,.92) } }
  @keyframes hillside-light { to { translate:-48% 15%; border-radius:38% 62% 43% 57%/65% 39% 61% 35%; scale:.92 1.12 } }
  html:active-view-transition-type(enter-page)::view-transition-new(root) { animation:next-sheet .32s var(--ease) both }
  html:active-view-transition-type(enter-page)::view-transition-old(root) { animation:under-sheet .32s var(--ease) both }
  html:active-view-transition-type(return-page)::view-transition-old(root) { animation:next-sheet .28s ease-in-out reverse both; z-index:2 }
  html:active-view-transition-type(return-page)::view-transition-new(root) { animation:under-sheet .28s ease-in-out reverse both }
  @keyframes next-sheet { from { translate:24% 0; opacity:.25 } }
  @keyframes under-sheet { to { translate:-7% 0; scale:.984; opacity:.34 } }
}
@property --index-angle { syntax:"<angle>"; inherits:false; initial-value:0deg }
@media(prefers-reduced-motion:no-preference) {
  #body-wrap #post :is(.atlas-card,.egg-tile).lit::after { animation:entry-wash .38s var(--ease) both }
  @keyframes entry-wash { from { clip-path:inset(var(--arrival,0 100% 0 0)); opacity:.1 } to { clip-path:inset(0) } }
  @supports (mask-composite:exclude) {
    #body-wrap #post :is(.atlas-card,.egg-tile):is(.lit,:focus-visible,:target)::before {
      content:""; position:absolute; inset:-1px; padding:1.5px; pointer-events:none; border-radius:inherit;
      background:conic-gradient(from var(--index-angle),transparent 65%,var(--scene,#84a2b3) 82%,#fad99b 93%,transparent);
      mask:linear-gradient(white 0 0) content-box,linear-gradient(white 0 0);
      mask-composite:exclude; animation:entry-beam 1s cubic-bezier(.42,.24,.24,.89) both
    }
  }
  @keyframes entry-beam { from { opacity:0; --index-angle:40deg } 23%,80% { opacity:1 } to { opacity:0; --index-angle:420deg } }
}
)css"
R"css(
#body-wrap #post .report-data .daily-swell .by-day [data-point]::after {
  left:50%; right:auto; translate:calc(-100% * (var(--index) + .5) / var(--slots)) -100%
}
#body-wrap #post .ledger .plot .scale-base { color:var(--accent-ink); font-weight:650 }
#body-wrap #post .ledger.paired:has(#sampling:checked) .plot { --accent-ink:var(--sample-ink,#986133) }
@media(prefers-color-scheme:dark){ html[data-theme=auto] { --sample-ink:#f3c992 } }
html[data-theme=dark] { --sample-ink:#f3c992 }
@container(max-width:530px) {
  #body-wrap #post .ledger.paired:has(#sampling:checked) .plot { min-width:71px; width:23% }
  #body-wrap #post .report-data .daily-swell .by-day span:first-of-type small { left:5%; translate:0 }
  #body-wrap #post .report-data .daily-swell .by-day span:last-of-type small { right:5%; left:auto; translate:0 }
}
)css"
R"css(
/* Small screens keep the date on the left. Wrap short headings before
   offering horizontal scrolling for genuinely long values. */
@container(max-width:490px) {
  #body-wrap #post .ledger table :is(td,th) { padding-inline:3px }
  #body-wrap #post .ledger table thead th:not(.plot,:first-child) {
    white-space:normal; text-wrap:balance; line-height:1.3; padding-block:6px; overflow-wrap:normal
  }
  #body-wrap #post .ledger table thead th:is(.base,.amount,.category,.rate) { max-width:5em }
  #body-wrap #post .ledger table :is(th,td).category { text-align:center; min-width:2.38em }
  #body-wrap #post .ledger table thead th.category { max-width:3.8em; padding-inline:2px }
  #body-wrap #post .ledger .ledger-scroll { scroll-padding-left:74px }
  #body-wrap #post .ledger table thead .plot { text-align:right }
  #body-wrap #post .ledger.paired:has(#sampling:checked) .plot { min-width:50px }
  #body-wrap #post .report-data .daily-swell .by-day span:not(:last-child):nth-of-type(2) small { display:block }
  #body-wrap #post .replay .lane { grid-template-columns:6em minmax(0,1fr) 4.5em 4.1em }
}
@container(max-width:361px) {
  #body-wrap #post .ledger table :is(td,th) { font-size:12px; padding-inline:2px }
  #body-wrap #post .ledger table tr>:first-child { padding-left:0 }
  #body-wrap #post .ledger table thead th:is(.category,.amount) { max-width:2.9em }
  #body-wrap #post .ledger table thead th.category { padding-inline:1px }
  #body-wrap #post .week-compare a { padding:9px; font-size:13px }
  #body-wrap #post .week-compare small { font-size:12px }
}
)css"
R"css(
/* Keep the same scene on the desktop preview and the touch menu.
   A closed drawer does not load its background images. */
@media(max-width:985px) {
  #page-header #nav #nav-toggle:checked~#menus .menus_items:has(.nav-proof) {
    grid-template-columns:repeat(4,minmax(0,1fr));gap:9px
  }
  #page-header #nav #nav-toggle:checked~#menus .menus_items:has(.nav-proof) .menus_item {grid-column:auto}
  #page-header #nav #nav-toggle:checked~#menus .menus_item a.site-page:has(.nav-proof) {
    position:relative;isolation:isolate;min-width:0;overflow:hidden;display:flex;flex-flow:row nowrap;
    justify-content:flex-start;align-items:flex-end;text-align:left;gap:5px;padding:10px;height:clamp(84px,14vw,112px);
    font:650 15px/1.35 var(--round);letter-spacing:.02em;color:#fff!important;background:#223955;
    text-shadow:0 1px 5px #081329!important;border-radius:7px 15px;box-shadow:none;backdrop-filter:none
  }
  #page-header #nav #nav-toggle:checked~#menus .site-page .nav-proof {
    display:block; position:absolute;z-index:-1;inset:0;margin:0;pointer-events:none;font-size:0;
    background:var(--paper),#223955
  }
  #page-header #nav #nav-toggle:checked~#menus .site-page:has(.nav-proof)>.ico {
    width:18px;height:18px;color:#fff;filter:drop-shadow(0 1px 3px #0c1922);margin-bottom:1px;flex:0 0 auto
  }
  #page-header #nav #nav-toggle:checked~#menus .site-page:has(.nav-proof) span {
    min-width:0;white-space:normal;overflow-wrap:anywhere;color:#fff
  }
  #page-header #nav #nav-toggle:checked~#menus .site-page:is([aria-current],:focus-visible):has(.nav-proof){
    outline:2px solid var(--accent-ink);outline-offset:2px
  }
  #page-header #nav #nav-toggle:checked~#menus .site-page[aria-current] .nav-proof:after {
    content:"";display:block;position:absolute;inset:8px 9px auto auto;height:8px;width:8px;
    background:white;box-shadow:0 1px 4px #182a53aa;transform:rotate(45deg)
  }
}
@media(max-width:635px) {
  #page-header #nav #nav-toggle:checked~#menus .menus_items:has(.nav-proof) {grid-template-columns:repeat(2,minmax(0,1fr))}
}
@media(max-width:365px) {
  #page-header #nav #nav-toggle:checked~#menus .menus_item a.site-page:has(.nav-proof) {font-size:14px;padding:9px;gap:4px}
}
@media(max-width:985px) and (prefers-reduced-motion:no-preference) {
  #page-header #nav #nav-toggle:checked~#menus .site-page .nav-proof{
    animation:mini-landscape .54s var(--arrival,0ms) cubic-bezier(.18,.68,.21,1) backwards
  }
  @keyframes mini-landscape {from{opacity:.25;transform:scale(1.1) translateY(4px)}}
}
@media(min-width:986px) {
  #page-header #nav #menus .site-page:focus-visible{outline:2px solid currentColor;outline-offset:3px}
}
)css";

inline const std::string styles = std::string(solitude).append(reportStyles,sizeof(reportStyles)-1).append(atlasStyle);

// Public cache revision only. URLs remain local when illustration hosting changes.
inline std::string Revision(std::string_view data) {
    return std::to_string(data.size()) + "-" + std::to_string(std::hash<std::string_view>{}(data));
}

inline const std::string& StyleRevision() {
    static const auto revision = Revision(styles);
    return revision;
}

// The visual enhancement is a separate same-origin, versioned asset. It is
// never evaluated by the service or required to browse the report.
inline const std::string& MotionAsset() {
    static const auto source=[] {
        std::ifstream input("web/motion.js",std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
    }();
    return source;
}

inline const std::string& MapAsset() {
    static const auto source=[] {
        std::ifstream input("web/map.js",std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
    }();
    return source;
}

inline const std::string& MapRevision() {
    static const auto revision=Revision(MapAsset());
    return revision;
}

inline const std::string& MotionRevision() {
    static const auto revision=Revision(MotionAsset());
    return revision;
}



} // namespace kibo::web
