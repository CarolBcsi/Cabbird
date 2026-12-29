#pragma once

#include <string_view>

namespace kibo::web {

inline constexpr std::string_view atlasStyle = R"atlas(
.talent-lines{list-style:none;margin:1.3rem 0;padding:0;font-variant-numeric:tabular-nums}
.talent-lines li{display:grid;grid-template-columns:minmax(9em,1.4fr) minmax(6em,2fr) minmax(6em,.8fr);gap:1em;align-items:center;position:relative;padding:.72em .2em}
.talent-lines li+li{border-top:1px dashed color-mix(in srgb,currentColor 14%,transparent)}
.talent-lines li>span:first-child{display:grid;line-height:1.6}
.talent-lines small,.weekly-list small{display:block;font-size:.84em;font-weight:400;opacity:.78}
.talent-lines .talent-score{text-align:right}
.talent-lines .talent-axis{display:block;position:relative;margin-inline:.6rem;height:2.6em;isolation:isolate;background:repeating-linear-gradient(90deg,color-mix(in srgb,currentColor 14%,transparent) 0 1px,transparent 1px 25%)}
.talent-axis:before{content:"";position:absolute;inset:50% 0 auto;border-top:1px dotted color-mix(in srgb,currentColor 35%,transparent)}
.talent-axis:after{content:"";position:absolute;left:var(--trait-p);top:50%;width:.84rem;aspect-ratio:1;translate:-50% -50%;rotate:45deg;border-radius:50% 14% 50% 12%;background:linear-gradient(135deg,#e8f7e7 3%,var(--trait-tint) 38% 67%,color-mix(in srgb,var(--trait-tint),#253344 38%));box-shadow:3px 4px 8px color-mix(in srgb,var(--trait-tint),transparent 53%);transition:scale .35s,translate .35s}
.talent-lines li:hover .talent-axis:after{scale:1.32;translate:-50% -68%}
.weekly-list{display:flex;gap:1em 2em;flex-wrap:wrap;margin:1.15em 0}
.weekly-list a{display:flex;align-items:center;gap:.88em;min-width:0;flex:1 1 15em}
.weekly-list a>span{line-height:1.7}
.weekly-list img{width:4.4em;height:4.4em;object-fit:contain}
@media(max-width:570px){
 .talent-lines li{grid-template-columns:minmax(0,1fr) 6em;gap:.08em .65em}
 .talent-lines .talent-axis{grid-row:2;grid-column:1/-1;height:1.65em}
 .talent-lines li>span:first-child{overflow-wrap:anywhere}
}
@media(prefers-reduced-motion:reduce){.talent-lines .talent-axis:after{transition:none}}
details.notice-usage{border-block-end:1px solid color-mix(in srgb,currentColor 13%,transparent);padding:.4em 0}
details.notice-usage>summary{font-weight:600;cursor:pointer;min-height:42px;display:flex;align-items:center;gap:.6em}
details.notice-usage>summary:before{content:"＋";opacity:.65}
details.notice-usage[open]>summary:before{content:"−"}
details.notice-usage table{margin:.6em 0 1em;width:100%}
)atlas";

} // namespace kibo::web
