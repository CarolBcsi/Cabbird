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

/* Keep the field guide in the same reading column as the daily report. */
#post .atlas{--rule:color-mix(in srgb,currentColor 14%,transparent);--wash:color-mix(in srgb,var(--efu-main) 7%,transparent);font-variant-numeric:tabular-nums;line-height:1.72;overflow-wrap:anywhere}
#post .atlas :is(nav,dl,figure,p,ul){margin-block:.65rem}
#post .atlas :is(h2,h3){margin:1.5rem 0 .75rem;line-height:1.42;text-wrap:balance}
#post .atlas .atlas-heading small{font-size:.72em;font-weight:500;margin-inline-start:.4em;color:var(--efu-secondtext)}
#post .atlas a{color:var(--accent-ink);text-decoration:none;border:none}
#post .atlas a:hover{color:var(--efu-main)}
#post .atlas :is(a,summary,input,button):focus-visible{outline:2px solid var(--accent-ink);outline-offset:3px}
#post .atlas :is(.atlas-nav,.atlas-locale,.atlas-locale>div,.atlas-links,.atlas-pages,.atlas-search,.atlas-return){display:flex;align-items:center;flex-wrap:wrap;gap:.25em .8em}
#post .atlas .atlas-nav{padding-bottom:.7em;border-bottom:1px solid var(--rule);gap:.24em 1.2em}
#post .atlas :is(.atlas-nav,.atlas-locale,.atlas-pages,.atlas-return) a{position:relative;min-height:42px;display:inline-flex;align-items:center;text-wrap:nowrap;transition:color .2s}
#post .atlas :is(.atlas-nav,.atlas-locale,.atlas-pages) a:not([aria-current]){color:var(--efu-fontcolor)}
#post .atlas :is(.atlas-nav,.atlas-locale,.atlas-pages) [aria-current]{font-weight:750}
#post .atlas :is(.atlas-nav,.atlas-locale,.atlas-pages) a:after{content:"";position:absolute;inset:auto 0 0;height:2px;border-radius:2px;background:var(--efu-main);transform-origin:left;scale:0 1;transition:scale .32s var(--ease)}
#post .atlas :is(.atlas-nav,.atlas-locale,.atlas-pages) a:is([aria-current],:hover,:focus-visible):after{scale:1}
#post .atlas .atlas-locale{justify-content:space-between;font-size:.9em}
#post .atlas .atlas-locale>div>span{color:var(--efu-secondtext)}
#post .atlas .atlas-search{flex-wrap:nowrap;padding:.32em .45em .32em .95em;background:var(--wash);border:1px solid var(--rule);border-radius:1em;margin:1.25em 0;gap:.5em}
#post .atlas .atlas-search>input[type=search]{padding:0;border:0;flex:1;min-width:4em;background:none;color:inherit;box-shadow:none;font:inherit;font-size:max(1em,16px);height:42px}
#post .atlas .atlas-search button{display:inline-flex;align-items:center;justify-content:center;gap:.48em;cursor:pointer;background:var(--accent-ink);color:var(--efu-card-bg);border:0;border-radius:.8em;min-height:43px;font:inherit;font-weight:650;padding:.42em .95em;white-space:nowrap}
#post .atlas .atlas-search>a{padding:.5rem}
#post .atlas .atlas-list{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,13.2rem),1fr));gap:.45rem 1.45rem}
#post .atlas .atlas-card{display:flex;align-items:center;gap:.7em;min-width:0;min-height:5.6rem;padding:.55em .22em;background:none;border-bottom:1px solid var(--rule);color:inherit;line-height:1.45;transition:color .2s,border-color .2s,background .2s}
#post .atlas .atlas-card:is(:hover,:focus-visible){border-color:var(--efu-main);background:linear-gradient(100deg,var(--wash),transparent);color:var(--accent-ink)}
#post .atlas .atlas-card img,#post .atlas .atlas-path img,#post .atlas .atlas-media img{object-fit:contain;flex:none;margin:0;max-height:100%;filter:drop-shadow(.08em .35em .34em #26435c28);border-radius:.4em}
#post .atlas .atlas-card img{width:clamp(3.2rem,5vw,4.2rem);height:auto;aspect-ratio:1}
#post .atlas .atlas-card>span:not(.no-art){min-width:0;display:grid;gap:.28em}
#post .atlas :is(small,.atlas-meta,.atlas-empty){color:var(--efu-secondtext);font-size:.88em;overflow-wrap:anywhere}
#post .atlas .atlas-links{gap:.4rem 1.2rem}
#post .atlas .atlas-links a{padding:.38em .05em}
#post .atlas .atlas-more{text-align:right}
#post .atlas .atlas-pages{justify-content:center;margin-top:1.8rem;gap:.26rem}
#post .atlas .atlas-pages a{min-width:2.6rem;justify-content:center}
#post .atlas .atlas-focus{display:flex;gap:clamp(1em,2.6vw,2.2em);align-items:center;padding:1.35em .7em;background:linear-gradient(120deg,transparent 5%,var(--wash) 48%,transparent 93%);border-block:1px solid var(--rule)}
#post .atlas .atlas-focus h2{margin:0 0 .5em}
#post .atlas .atlas-focus>div{min-width:0;flex:1}
#post .atlas .atlas-media{margin:0;max-width:44%;display:grid;place-items:center}
#post .atlas .atlas-media img{max-width:100%;max-height:24em}
#post .atlas :is(.atlas-stock,.atlas-pet) .atlas-media img{height:auto;aspect-ratio:1}
#post .atlas .atlas-facts>div{display:grid;grid-template-columns:minmax(4.6em,18%) minmax(0,1fr);gap:.8em;padding:.83em 0;border-bottom:1px dashed var(--rule)}
#post .atlas .atlas-facts dt{color:var(--efu-secondtext);font-weight:550}
#post .atlas .atlas-facts dd{margin:0;min-width:0;white-space:normal}
#post .atlas .atlas-path{display:flex;flex-wrap:wrap;align-items:center;gap:1.2em 1.6em;margin:1em 0 2em}
#post .atlas .atlas-path>a,#post .atlas .atlas-cost{display:grid;justify-items:center;align-content:start;gap:.35em;text-align:center;max-width:10rem;line-height:1.45}
#post .atlas .atlas-path>a[aria-current]{color:var(--efu-fontcolor)}
#post .atlas .atlas-path>a[aria-current] b{border-bottom:2px solid var(--efu-main)}
#post .atlas .atlas-cost{font-size:.9em}
#post .atlas .atlas-cost strong{font-weight:400;font-size:1.8rem;line-height:1;color:var(--accent-ink)}
#post .atlas .atlas-notes{list-style:none;padding:0}
#post .atlas .atlas-notes li{display:flex;flex-wrap:wrap;gap:.3em .65em;align-items:baseline;padding:.64em 0;border-bottom:1px dashed var(--rule)}
#post .atlas .atlas-notes li>span{flex:1 1 16em}
#post .atlas details{background:none;color:inherit;border:0;border-bottom:1px solid var(--rule);border-radius:0;box-shadow:none;padding:0;margin:.33em 0}
#post .atlas details>summary{display:flex;align-items:center;gap:.7em;list-style:none;min-height:48px;padding:.66em 0;cursor:pointer;color:inherit;font-weight:650;line-height:1.52}
#post .atlas details>summary:after{content:"＋";margin-left:auto;opacity:.7}
#post .atlas details[open]>summary:after{content:"−"}
#post .atlas details summary::-webkit-details-marker{display:none}
#post .atlas details>summary img{margin:0;object-fit:contain;width:2.4em;height:2.4em}
#post .atlas .atlas-skill p{overflow-wrap:anywhere}
#post .atlas .atlas-aliases{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(13rem,100%),1fr));gap:.66em 1.3em;margin:1em 0}
#post .atlas .atlas-aliases>*{display:grid;align-content:start;gap:.12em}
#post .atlas .atlas-index{margin-top:2.3em}
#post .atlas .gift-codes{display:block;color:inherit;font-size:inherit}
#post .atlas .gift-code{display:block;padding:.5em 0 .85em;border-bottom:1px dashed var(--rule)}
#post .atlas .gift-code h4{display:flex;gap:.65em;align-items:baseline;flex-wrap:wrap;margin:.55em 0}
#post .atlas .gift-code code{font:650 1.13em/1.65 ui-monospace,monospace;letter-spacing:.05em;user-select:all;color:var(--accent-ink);background:none;padding:0;word-break:break-word}
#post .atlas #entries,#post .atlas #sources{scroll-margin-top:6rem}
@media(max-width:600px){
#post .atlas .atlas-nav{gap:.14em 1em;font-size:.95em}
#post .atlas .atlas-locale>div{gap:.18em .82em}
#post .atlas .atlas-locale{justify-content:flex-start}
#post .atlas .atlas-list{grid-template-columns:repeat(2,minmax(0,1fr));gap:.25rem .8rem}
#post .atlas .atlas-card{flex-direction:column;text-align:center;align-items:center;gap:.35em;padding:.75em .12em}
#post .atlas .atlas-card:has(img) img{width:4rem}
#post .atlas .atlas-focus{flex-wrap:wrap;justify-content:center;gap:.8em;padding:.9em 0}
#post .atlas .atlas-media{max-width:90%;width:100%}
#post .atlas .atlas-media img{max-height:14em}
#post .atlas .atlas-focus>div{flex-basis:100%}
#post .atlas .atlas-path{gap:1em}
#post .atlas .atlas-pages a{min-width:2.1em}
#post .atlas .atlas-cost{max-width:6em}
#post .atlas .atlas-search button .ico{display:none}
#post .atlas .atlas-search button{padding-inline:.65em}
}
@media(prefers-reduced-motion:reduce){
#post .atlas *,#post .atlas *:before,#post .atlas *:after{animation:none!important;transition:none!important}
}

#body-wrap #post .atlas-draw-row{display:grid;grid-template-columns:minmax(0,1fr) auto;align-items:center;gap:.25em .45em}
#body-wrap #post .atlas-draw-row>a:first-child{width:100%;min-width:0}
#body-wrap #post .report-data a.atlas-action{display:inline-flex;align-items:center;justify-content:center;flex:none;gap:.34em;min-width:3.4em;min-height:40px;text-align:center;white-space:nowrap;line-height:1.4;font-size:14px;color:var(--accent-ink);padding:0 .2em;border:none;background:none}
#body-wrap #post .tile-actions{flex-wrap:wrap}
#body-wrap #post .atlas-quick{display:flex;flex-wrap:wrap;gap:.5em 1em;margin:1.2em 0}
#body-wrap #post .atlas-quick a{padding:.3em 0;color:var(--accent-ink)}
#body-wrap #post .atlas-quick .ico{margin-right:.4em}
#body-wrap #post .atlas{background:none}
#body-wrap #post .atlas>div#entries>.atlas-heading{display:flex;align-items:center;margin:.75em 0;gap:.3em}
#body-wrap #post .atlas .atlas-focus{position:relative;isolation:isolate;overflow:hidden;overflow:clip;border-block:0;padding:clamp(.75rem,2vw,1.8rem);border-radius:1.15rem}
#body-wrap #post .atlas .atlas-focus:before{content:"";position:absolute;inset:0;z-index:-1;background-image:var(--chapter-image,var(--city));background-size:cover;background-position:50% 46%;opacity:.19;mask-image:linear-gradient(105deg,#000 0%,#0008 45%,#0003 80%,#0009)}
#body-wrap #post .atlas .atlas-focus h2{margin:0;font-size:clamp(1.35rem,2.3vw,2.1rem);padding:0;border:0;line-height:1.4}
#body-wrap #post .atlas .atlas-focus h2:before{display:none}
#body-wrap #post .atlas .atlas-meta .element{display:inline-block;vertical-align:middle;margin:0 .3rem 0 0}
#body-wrap #post .atlas-card>span,#body-wrap #post .atlas-card b{line-height:1.5;overflow-wrap:anywhere}
#body-wrap #post .atlas-card img{background:radial-gradient(ellipse at 53% 78%,color-mix(in srgb,var(--efu-main) 13%,transparent),transparent 70%);min-height:3rem}
#body-wrap #post .atlas :is(.atlas-links,.atlas-return,.atlas-path,.atlas-skill,.atlas-aliases) a{font-weight:550}
#body-wrap #post .atlas :is(.atlas-skill,.atlas-notes,.atlas-facts){font-size:.96em}
#body-wrap #post .atlas .atlas-skill p{font-size:.98em;line-height:1.8}
#body-wrap #post .atlas .atlas-skill p+p{border-top:1px dotted var(--rule);padding-top:.55em}
#body-wrap #post .atlas .atlas-skill>summary{padding-block:.85em}
#body-wrap #post .atlas .atlas-search:focus-within{border-color:var(--accent-ink);box-shadow:0 6px 22px var(--wash)}
#body-wrap #post .atlas .atlas-search input{background:none;border:0!important;border-radius:0!important}
#body-wrap #post .atlas .atlas-pages a:is(:hover,:focus-visible){color:var(--accent-ink)}
#body-wrap #post .atlas .atlas-pages a[aria-current]{background:var(--wash);border-radius:.55em}
#body-wrap #post .atlas .atlas-nav{gap:.2rem 1rem}
@media (max-width:600px) {
#body-wrap #post .atlas .atlas-nav{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:.25em .42em}
#body-wrap #post .atlas .atlas-nav a{font-size:clamp(13px,3.65vw,16px);justify-content:center;text-wrap:balance;text-align:center;line-height:1.3}
#body-wrap #post .atlas .atlas-search{margin:.72em 0}
#body-wrap #post .atlas .atlas-focus:not(.atlas-pet) .atlas-media img{max-height:12.5rem}
#body-wrap #post .atlas .atlas-focus.atlas-pet .atlas-media{width:34%;max-width:8em}
#body-wrap #post .atlas .atlas-focus.atlas-pet>div{flex:1 1 52%}
#body-wrap #post .atlas .atlas-focus.atlas-pet .atlas-links{font-size:.9em;gap:0 .72em}
#body-wrap #post .atlas .atlas-title{font-size:1.18rem}
#body-wrap #post .atlas .atlas-locale{font-size:14px;gap:.14em 1em}
#body-wrap #post .atlas .atlas-card{font-size:.96em}
#body-wrap #post .atlas .gift-codes{font-size:.94em}
}

)atlas"
R"atlas(
/* The map and its reading list share one set of numbered coordinates. */
#body-wrap #post .field-layout{display:grid;grid-template-columns:minmax(0,1.35fr) minmax(16rem,1fr);gap:1.65em;align-items:start;isolation:isolate}
#body-wrap #post .field-map{position:sticky;top:85px;margin:0;padding:0;isolation:isolate}
#body-wrap #post .field-map>div{container-type:inline-size;position:relative;aspect-ratio:1;border-radius:1.4em .55em;isolation:isolate;background:var(--wash);box-shadow:0 22px 28px -24px #12293c88}
#body-wrap #post .field-map img{width:100%;height:100%;max-width:none!important;padding:0!important;object-fit:contain;display:block;border-radius:inherit;box-shadow:none;opacity:1;max-height:none;margin:0}
#body-wrap #post .field-map i{position:absolute;display:block;pointer-events:none;left:var(--east);top:var(--south);height:1px;transform-origin:0 50%;width:var(--reach);rotate:var(--angle);background:#fff8c9;filter:drop-shadow(0 0 2px #162341)}
#body-wrap #post .field-map i:after{content:"";position:absolute;right:0;top:0;translate:50% -50%;background:#fff6b9;width:6px;height:6px;border:1px solid #2b4045;border-radius:50%}
#body-wrap #post .field-map i.traced{height:2px;background:#ffe7ab;z-index:2}
#body-wrap #post .field-map i.traced:after{width:10px;height:10px;box-shadow:0 0 0 4px #ffee9b66}
#body-wrap #post .field-map figcaption{font-size:.86em;text-align:end;padding:.5em 0}
#body-wrap #post .field-map>div a,#body-wrap #post .field-rows em{position:absolute;left:var(--east);top:var(--south);translate:-50% -50%;display:grid;place-items:center;min-width:2.1em;height:2.1em;padding:0 .34em;border:1px solid #fff6d9;border-radius:50%;color:#fffce7;background:#173952;box-shadow:0 .12em .46em #1322379e;line-height:1;font:700 12px/1 var(--round);scroll-margin-block:26vh;z-index:1}
#body-wrap #post .field-map>div a:before{content:"";position:absolute;inset:-2px;border-radius:50%}
#body-wrap #post .field-map>div a:is(:focus-visible,:hover,:target,.traced){color:#112f3c;background:#ffdf93;z-index:3;box-shadow:0 0 0 3px #fff6ce8c,0 0 0 6px #112c4880}
#body-wrap #post .field-map>div a.traced{z-index:4}
#body-wrap #post .field-rows{list-style:none;margin:0;padding:0;line-height:1.4}
#body-wrap #post .field-rows li{margin:0;padding:0;scroll-margin-block:26vh;border-bottom:1px dotted var(--rule);list-style:none}
#body-wrap #post .field-rows li:before{content:none}
#body-wrap #post .field-rows li>a{display:flex;align-items:center;gap:.85em;padding:.85em .5em;color:inherit;font-weight:600}
#body-wrap #post .field-rows em{flex:none;position:static;translate:none;box-shadow:none;background:var(--wash);color:var(--accent-ink);border:1px solid var(--rule)}
#body-wrap #post .field-rows small{display:block;line-height:1.6;font-weight:450;color:var(--efu-secondtext);font-size:.83em;padding-top:.32em}
#body-wrap #post .field-rows li:is(:focus-within,:hover,:target,.traced){background:linear-gradient(104deg,var(--wash),transparent);color:var(--accent-ink)}
#body-wrap #post .field-rows li:is(:focus-within,:hover,:target,.traced) em{color:var(--efu-card-bg);background:var(--accent-ink)}
@media(max-width:780px){
 #body-wrap #post .field-layout{grid-template-columns:minmax(0,1fr);gap:.6em}
 #body-wrap #post .field-map{position:relative;top:0}
 #body-wrap #post .field-rows li>a{min-height:4em}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .field-map>div a{animation:place-pin .52s var(--ease) backwards;transition:scale .25s,background .18s,box-shadow .26s}
 #body-wrap #post .field-map>div a:nth-child(3n){animation-delay:94ms}
 #body-wrap #post .field-map>div a:nth-child(3n+1){animation-delay:164ms}
 #body-wrap #post .field-map>div a:is(.traced,:target,:focus-visible){scale:1.2}
 @keyframes place-pin{from{opacity:.35;scale:.68;transform:translateY(-8px)}65%{transform:translateY(2px)}}
 #body-wrap #post .field-rows li{transition:opacity .38s,color .28s}
 @supports (animation-timeline:view()){
  #body-wrap #post .field-rows li:not(:target,:focus-within,.traced){animation:read-site linear both;animation-timeline:view();animation-range:cover}
  @keyframes read-site{0%,100%{opacity:.52}18%,82%{opacity:1}}
 }
}

)atlas";

} // namespace kibo::web
