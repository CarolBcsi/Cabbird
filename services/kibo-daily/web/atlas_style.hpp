#pragma once

#include <string_view>

namespace kibo::web {

// Use the array extent so even long stylesheets need no constexpr character scan.
inline constexpr char atlasStyleBytes[] = R"atlas(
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
#post .atlas{--cut:var(--rule);--rule:color-mix(in srgb,currentColor 14%,transparent);--wash:color-mix(in srgb,var(--efu-main) 7%,transparent);font-variant-numeric:tabular-nums;line-height:1.72;overflow-wrap:anywhere}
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
#post .atlas .atlas-search>a{padding:.5rem;min-width:44px;text-align:center;white-space:nowrap}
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
#body-wrap #post .field-map>div>i{position:absolute;display:block;pointer-events:none;left:var(--east);top:var(--south);height:1px;transform-origin:0 50%;width:var(--reach);rotate:var(--angle);background:#fff8c9;filter:drop-shadow(0 0 2px #162341)}
#body-wrap #post .field-map>div>i:after{content:"";position:absolute;right:0;top:0;translate:50% -50%;background:#fff6b9;width:6px;height:6px;border:1px solid #2b4045;border-radius:50%}
#body-wrap #post .field-map>div>i.traced{height:2px;background:#ffe7ab;z-index:2}
#body-wrap #post .field-map>div>i.traced:after{width:10px;height:10px;box-shadow:0 0 0 4px #ffee9b66}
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

)atlas"
R"atlas(

/* Both views share the same geographic points, labels have their own
   collision layout. The enlarged view is only a crop of the image. */
#body-wrap #post .field-map>div{overflow:clip}
#body-wrap #post .field-map>div [data-spot]{--east:var(--px);--south:var(--py);--reach:var(--pr);--angle:var(--pa)}
#body-wrap #post .field-map input.field-wide{position:absolute;clip-path:inset(50%);width:1px;height:1px;opacity:0;padding:0;margin:0;display:block}
#body-wrap #post .field-map .field-wide:checked~div [data-spot]{--east:var(--ox);--south:var(--oy);--reach:var(--or);--angle:var(--oa)}
#body-wrap #post .field-map img{transform-origin:0 0;border-radius:0;transform:scale(var(--enlarge,1)) translate(var(--cx,0),var(--cy,0))}
#body-wrap #post .field-map .field-wide:checked~div img{transform:none}
#body-wrap #post .field-map figcaption{display:flex;align-items:center;justify-content:flex-end;gap:.6rem;padding:.1rem 0}
#body-wrap #post .field-map figcaption :is(label,a){display:flex;align-items:center;gap:.42em;min-height:44px;cursor:pointer;font:inherit;color:var(--accent-ink);font-weight:650}
#body-wrap #post .field-map figcaption label{margin-inline-end:auto;border-radius:1rem}
#body-wrap #post .field-map .field-wide:focus-visible~figcaption label{outline:2px solid;outline-offset:3px}
#body-wrap #post .field-map .field-wide:checked~figcaption label span:first-of-type,
#body-wrap #post .field-map .field-wide:not(:checked)~figcaption label span:last-of-type{display:none}
#body-wrap #post .field-map:has(.traced)>div>i:not(.traced){opacity:.32}
#body-wrap #post .field-map>div a.near{background:#186768;box-shadow:0 0 0 2px #fffff592}
#body-wrap #post .field-map>div a.traced{background:#ffeab1;color:#142744}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .field-map>div a{transition:scale .22s,background .2s,box-shadow .22s,left .38s var(--ease),top .38s var(--ease)}
 #body-wrap #post .field-map img{transition:transform .38s var(--ease)}
 #body-wrap #post .field-map>div>i{transition:opacity .25s,left .38s var(--ease),top .38s var(--ease),rotate .38s var(--ease),width .38s var(--ease)}
 #body-wrap #post .field-map :checked~figcaption .ico{transform:rotate(70deg)}
 #body-wrap #post .field-map figcaption .ico{transition:transform .45s var(--ease)}
 #body-wrap #post .field-map>div>i.traced:after{animation:survey-ping .62s ease-out}
 @keyframes survey-ping{from{box-shadow:0 0 0 1px #fffadacc}to{box-shadow:0 0 0 18px #fffada00}}
}

)atlas"
R"atlas(

#body-wrap #post .atlas :is(#entries,#sources){scroll-margin-top:84px}
#body-wrap #post .atlas .atlas-card{scroll-margin-top:1rem}
#body-wrap #post .atlas .atlas-card:target{background:linear-gradient(110deg,var(--wash),transparent);box-shadow:inset 3px 0 var(--efu-main)}
#body-wrap #post .atlas .atlas-search{position:relative;margin:.95em 0 .15em;gap:.45em}
#body-wrap #post .atlas-search:focus-within{box-shadow:0 0 0 2px var(--accent-ink);border-color:transparent}
#body-wrap #post .atlas-search>label{position:absolute;inset:auto auto 100% 1.2em;color:var(--accent-ink);background:var(--efu-card-bg);font-size:.76em;font-weight:650;line-height:1.25;padding:0 .55em;border-radius:1em;opacity:0;translate:0 100%}
#body-wrap #post .atlas-search:focus-within>label{opacity:1;translate:0 44%}
#body-wrap #post .atlas .search-tray,#body-wrap #post .atlas .atlas-return{display:flex;align-items:flex-start;flex-wrap:wrap;gap:.25rem 1.1em}
#body-wrap #post .atlas .search-tray{font-size:.91em;justify-content:space-between;margin-bottom:.55em}
#body-wrap #post .atlas .find-more,#body-wrap #post .atlas .edition-note>summary{display:flex;align-items:center;justify-content:flex-start;gap:.42em;min-height:44px;border:none;padding:0;background:none;color:var(--accent-ink);font:inherit;font-weight:600;cursor:pointer}
#body-wrap #post .atlas .atlas-return{font-size:.94em;margin:.18em 0 .85em;align-items:center}
#body-wrap #post .atlas .atlas-return>a{min-width:0;overflow-wrap:anywhere}
#body-wrap #post .atlas .atlas-return .find-more{margin-left:auto}
#body-wrap #post .atlas .edition-note{padding:0;margin:0;border:0;box-shadow:none;background:transparent}
#body-wrap #post .atlas .edition-note>summary{color:var(--efu-secondtext);font-weight:500;font-size:.95em}
#body-wrap #post .atlas .edition-note>summary:after{content:"+";margin-left:.1em}
#body-wrap #post .atlas .edition-note[open]>summary:after{content:"−"}
#body-wrap #post .atlas .edition-note p{color:var(--efu-secondtext);margin:0 0 .6em;line-height:1.65}
#body-wrap #post .atlas .honor-intro{padding-top:.65em;margin:0 0 .2em}
#body-wrap #post .atlas .honor-intro>h2{font-size:clamp(1.22em,3.2vw,1.72em);line-height:1.45;margin:0;text-wrap:balance}
#body-wrap #post .atlas .honor-intro>p{margin:.28em 0 .4em;color:var(--efu-secondtext);font-size:.93em}
#body-wrap #post .atlas .honor-groups{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(11.6rem,100%),1fr));column-gap:1em;margin:.62em 0;font-variant-numeric:tabular-nums}
#body-wrap #post .atlas .honor-groups a{min-height:44px;display:flex;align-items:center;padding:.52em 0;border-bottom:1px dotted var(--rule);font-size:.92em;line-height:1.4}
#body-wrap #post .atlas .honor-groups a[aria-current]{box-shadow:inset 0 -2px var(--accent-ink);color:var(--accent-ink)}
#body-wrap #post .atlas-finder{width:min(37rem,calc(100vw - 3rem));max-height:min(47rem,86dvh);box-sizing:border-box;padding:clamp(1.4rem,3vw,2.3rem);inset:0;margin:auto;color:var(--efu-fontcolor);background:var(--efu-card-bg);border:1px solid var(--rule);border-radius:1.6rem .92rem;box-shadow:0 30px 80px -26px #07173b75;overscroll-behavior:contain}
#body-wrap #post .atlas-finder::backdrop{background:#081c3f68;backdrop-filter:blur(5px)}
#body-wrap #post .atlas-finder header,#body-wrap #post .finder-entry{display:flex;align-items:center;gap:.6em;justify-content:space-between}
#body-wrap #post .atlas-finder header{margin-bottom:.82em;position:static;padding:0;background:none}
#body-wrap #post .atlas-finder h2{font-size:1.4rem;margin:0;padding:0}
#body-wrap #post .atlas-finder button{display:grid;place-items:center;font:inherit;min-width:44px;height:44px;border-radius:2em;cursor:pointer;background:var(--wash);color:var(--accent-ink);border:0}
#body-wrap #post .atlas-finder header button{font-size:1.6rem}
#body-wrap #post .finder-entry button{background:var(--accent-ink);color:var(--efu-card-bg);font-weight:650;white-space:nowrap;padding:0 1.15rem}
#body-wrap #post .finder-entry input{flex:1;width:100%;min-width:0;height:48px;border-radius:.95em;background:var(--wash);color:inherit;border:1px solid var(--rule);font:inherit;font-size:max(16px,1em);padding:0 .9em}
#body-wrap #post .finder-entry input:focus{outline:2px solid var(--accent-ink);outline-offset:1px}
#body-wrap #post .atlas-finder p{font-size:.91em;margin:1.25em 0 .33em;color:var(--efu-secondtext)}
#body-wrap #post .finder-grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:.35em}
#body-wrap #post .finder-grid a{display:flex;min-height:44px;align-items:center;gap:.46em;line-height:1.45}
#body-wrap #post .atlas-finder .atlas-path{display:flex;flex-wrap:wrap;gap:.35em 1em;padding:0}
#body-wrap #post .atlas-finder .atlas-path a{display:flex;align-items:center;gap:.5em;padding:0 .18em;min-height:48px}
#body-wrap #post .atlas-finder .atlas-path img{width:42px;aspect-ratio:1}
@media(max-width:680px){
 #body-wrap #post .atlas-finder{width:100%;max-width:none;margin:auto 0 0;max-height:82dvh;border-radius:1.35rem 1.35rem 0 0;padding:1.25em 1.2em max(1.3em,env(safe-area-inset-bottom))}
 #body-wrap #post .atlas-finder .atlas-path{display:grid;grid-template-columns:repeat(3,minmax(0,1fr))}
 #body-wrap #post .atlas-finder .atlas-path a{display:grid;text-align:center;justify-items:center;gap:0;font-size:.92em}
 #body-wrap #post .finder-grid{grid-template-columns:repeat(2,minmax(0,1fr))}
 #body-wrap #post .atlas .honor-groups{grid-template-columns:repeat(2,minmax(0,1fr));column-gap:1.2em}
 #body-wrap #post .atlas .honor-groups a{font-size:.88em;text-wrap:pretty}
 #body-wrap #post .atlas .search-tray{gap:.15em .35em}
}
@supports not selector(:popover-open){
 #body-wrap #post .atlas :is(.atlas-finder,.find-more){display:none}
}

)atlas"
R"atlas(

@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .atlas-search{transition:box-shadow .2s,border-radius .3s var(--ease);transform-origin:left center}
 #body-wrap #post .atlas-search:focus-within{border-radius:1.65em}
 #body-wrap #post .atlas-search:has(>input[type=search]:focus)::after{content:"";position:absolute;inset:-2px;border:2px solid var(--accent-ink);border-radius:inherit;pointer-events:none;animation:search-gain .36s var(--ease)}
 #body-wrap #post .atlas-search>label{transition:opacity .2s,translate .3s var(--ease)}
 #body-wrap #post .atlas-search button,#body-wrap #post .finder-entry button{transition:border-radius .35s var(--ease),padding .3s var(--ease)}
 #body-wrap #post .atlas-search:focus-within button{border-radius:1.85em}
 #body-wrap #post .atlas-finder:popover-open{animation:search-lift .34s var(--ease)}
 #body-wrap #post .atlas-finder:popover-open::backdrop{animation:search-shade .3s both}
 #body-wrap #post .atlas-finder:popover-open .finder-entry{animation:search-out .48s var(--ease)}
 #body-wrap #post .atlas-finder:popover-open nav a{animation:find-item .34s var(--ease) .11s backwards}
 #body-wrap #post .atlas-finder:popover-open nav a:nth-child(3n+2){animation-delay:.16s}
 #body-wrap #post .atlas-finder:popover-open nav a:nth-child(3n){animation-delay:.21s}
 #body-wrap #post .atlas-finder .finder-grid a:is(:hover,:focus-visible) .ico{animation:find-glyph .53s var(--ease)}
 #body-wrap #post .atlas-finder a:is(:hover,:focus-visible) img{scale:1.11}
 #body-wrap #post .atlas-finder img{transition:scale .24s}
 #body-wrap #post .atlas .atlas-card:target{animation:pick-home .78s var(--ease)}
 #body-wrap #post .atlas .atlas-empty{animation:no-hits .4s ease-in-out}
 #body-wrap #post .atlas .honor-groups a,#body-wrap #post .atlas-nav a{transition:box-shadow .32s var(--ease)}
 #body-wrap #post .atlas :is(.atlas-nav,.atlas-locale,.atlas-pages) a:after{transition:scale .38s cubic-bezier(.32,1.62,.42,1)}
 #body-wrap #post .atlas :is(.atlas-nav,.atlas-locale,.atlas-pages) a[aria-current]:after{animation:tab-draw .38s cubic-bezier(.28,1.65,.5,1)}
 @keyframes search-gain{from{clip-path:inset(0 4% 0 0 round 1.5em)}to{clip-path:inset(-4px round 1.5em)}}
 @keyframes search-shade{from{opacity:0}}
 @keyframes search-out{from{clip-path:inset(0 50% 0 50% round 1.8em)}to{clip-path:inset(-6px round 1em)}}
 @keyframes search-lift{from{opacity:0;scale:.93;translate:0 1rem}}
 @keyframes find-item{from{opacity:0;translate:0 .58rem;filter:blur(2px)}}
 @keyframes find-glyph{0%{rotate:0}45%{rotate:-18deg;scale:1.13}80%{rotate:7deg}}
 @keyframes pick-home{from{box-shadow:inset 5px 0 var(--efu-main);background-color:var(--wash)}}
 @keyframes no-hits{22%,64%{translate:3px}44%,84%{translate:-3px}}
 @keyframes tab-draw{from{scale:.28 1}}
 @media(max-width:680px){
  #body-wrap #post .atlas-finder:popover-open{animation-name:search-sheet}
  @keyframes search-sheet{from{opacity:.3;translate:0 32%}70%{translate:0 -1%}}
 }
}

)atlas"
R"atlas(

/* Guide chapters use the journal's ink, paper and landscape. The divider
   across the three seats keeps each character above their own Kibo. */
#body-wrap #post .atlas .plan-heading{padding:.4em 0;margin:0}
#body-wrap #post .atlas .plan-heading h2{padding:0;margin:0;border:0}
#body-wrap #post .atlas .plan-heading h2 small{font-size:.66em;font-weight:500}
#body-wrap #post .plan-heading nav,#body-wrap #post .plan-modes{display:flex;align-items:center;gap:.45em 1.25em;flex-wrap:wrap}
#body-wrap #post .plan-heading nav{justify-content:space-between;margin-top:.4em}
#body-wrap #post .plan-heading nav>a{font-size:.94em}
#body-wrap #post .plan-heading .atlas-meta{margin:.38em 0;line-height:1.62}
#body-wrap #post .plan-modes{line-height:1.35;border-bottom:1px dotted var(--rule);margin:.2rem 0 .72rem;font-size:.93em}
#body-wrap #post .plan-modes a{display:inline-flex;align-items:center;min-height:44px;position:relative}
#body-wrap #post .plan-modes a:after{content:"";position:absolute;bottom:0;left:0;right:0;height:2px;border-radius:2px;background:var(--accent-ink);scale:0 1}
#body-wrap #post .plan-modes a[aria-current],#body-wrap #post .plan-picker a[aria-current]{color:var(--accent-ink);font-weight:750}
#body-wrap #post .plan-modes a:is([aria-current],:hover,:focus-visible):after{scale:1}
#body-wrap #post .atlas .plan-picker{border:0;padding:0;margin:.25rem 0 1.2rem}
#body-wrap #post .atlas .plan-picker summary{display:flex;align-items:center;gap:1em;line-height:1.5;min-height:44px;cursor:pointer;font-weight:650}
#body-wrap #post .plan-picker nav{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(5.3rem,100%),1fr));gap:.35em;padding-bottom:.4em}
#body-wrap #post .plan-picker a{position:relative;display:flex;flex-direction:column;align-items:center;text-align:center;padding:.4rem .13em;font-size:.86em;line-height:1.35;min-height:44px;text-wrap:balance;gap:.27em;border-radius:.55em}
#body-wrap #post .plan-picker a:is([aria-current],:hover,:focus-visible){background:var(--wash)}
#body-wrap #post :is(.plan-picker,.teammate) img{display:block;aspect-ratio:1;max-width:100%;object-fit:contain;margin:0;padding:0;background:transparent;box-shadow:none;border-radius:.8em;filter:drop-shadow(0 .24em .25em #142f4430)}
#body-wrap #post .plan-picker img{width:44px;height:44px}
#body-wrap #post .atlas .teammate{display:inline-flex;align-items:center;gap:.45em;line-height:1.48;max-width:100%;color:var(--accent-ink);text-wrap:balance;overflow-wrap:anywhere}
#body-wrap #post .teammate:has(img){min-height:44px}
#body-wrap #post .teammate img{width:48px;height:48px}
#body-wrap #post .teammate:is(:hover,:focus-visible) span{text-decoration:underline;text-underline-offset:.3em}
#body-wrap #post .plans{margin:.7em 0 1.55em}
#body-wrap #post .plans .party{position:relative;isolation:isolate;border:0;border-bottom:1px solid var(--rule);margin:0;padding:1.35em 0 1em;line-height:1.56;background:transparent;border-radius:0;box-shadow:none;min-width:0;overflow-wrap:anywhere}
#body-wrap #post .party header{display:flex;align-items:center;flex-wrap:wrap;justify-content:space-between;gap:.45em .7rem;line-height:1.55;margin:0 0 .74em;font-weight:700;background:none}
#body-wrap #post .party header>span{font-size:.93em;color:var(--efu-secondtext);font-weight:500}
#body-wrap #post .party footer,#body-wrap #post .source-jump{font:inherit;font-size:.9em;display:flex;align-items:center;justify-content:flex-end;gap:.35rem 1rem;flex-wrap:wrap;border:0;text-align:right;background:none;padding:0;margin:.65rem 0 0;min-height:36px}
#body-wrap #post .party footer a,#body-wrap #post .source-jump a{display:inline-flex;align-items:center;min-height:38px;opacity:.92}
#body-wrap #post .party .lineup{position:relative;isolation:isolate;display:grid;grid-template-columns:repeat(3,minmax(0,1fr));grid-template-rows:auto 1fr auto auto;column-gap:.48em;padding:1rem .3em .5rem;background:linear-gradient(120deg,transparent,var(--wash) 52%,transparent);border-radius:1.65em .56em;overflow:clip}
#body-wrap #post .party .lineup:before{position:absolute;inset:0;z-index:-1;content:"";background:var(--chapter-image,var(--city)) center 59%/cover;opacity:.145;mask-image:linear-gradient(to bottom,transparent,#000 28%,#000 75%,transparent)}
#body-wrap #post .party .seat{display:grid;grid-template-rows:subgrid;grid-row:1/5;text-align:center;min-width:0;gap:.5rem}
#body-wrap #post .seat+ .seat{border-inline-start:1px dashed var(--rule)}
#body-wrap #post .seat>div{display:flex;flex-direction:column;justify-content:flex-start;align-items:center;min-width:0;gap:.32em}
#body-wrap #post .seat small{display:block;font-weight:600;font-size:.85em;line-height:1.35;color:var(--efu-secondtext)}
#body-wrap #post .seat .teammate{flex-direction:column;justify-content:center;line-height:1.35;text-align:center;font-weight:680;font-size:1.02rem}
#body-wrap #post .seat .teammate img{width:clamp(48px,6.7vw,78px);height:auto}
#body-wrap #post .seat .carry{position:relative;margin-top:.55em;padding:.85rem 0 .24em;border-top:1px solid var(--rule);color:var(--accent-ink)}
#body-wrap #post .seat .carry:before{content:"";position:absolute;top:-4px;width:7px;height:7px;rotate:45deg;background:var(--efu-main);box-shadow:0 0 0 3px var(--efu-card-bg)}
#body-wrap #post .seat .carry img{width:clamp(43px,5.2vw,63px)}
#body-wrap #post .seat .carry .teammate{font-size:.95em;font-weight:580}
#body-wrap #post .party .or{font-size:.77rem;font-weight:500;margin:0 .43em;font-style:normal}
#body-wrap #post .party .lineup.pair{display:block;padding:.75rem}
#body-wrap #post .lineup.pair .seat{display:grid;grid-template-columns:1fr 1fr;grid-template-rows:auto 1fr}
#body-wrap #post .lineup.pair .seat>small{display:none}
#body-wrap #post .lineup.pair .carry{border:0;margin:0;padding:0;justify-content:center}
#body-wrap #post .lineup.pair .carry:before{display:none}
#body-wrap #post .party p{line-height:1.62;margin:.65em 0 0;font-size:.94em}
#body-wrap #post .plans:is(.build,.home){display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,18rem),1fr));column-gap:2em;align-items:stretch}
#body-wrap #post .plans:is(.build,.home) .party{display:flex;flex-direction:column}
#body-wrap #post .plans:is(.build,.home) .party footer{margin-top:auto;padding-top:.45rem}
#body-wrap #post .party dl{margin:0;line-height:1.6;font-size:.95em}
#body-wrap #post .party dl>div{display:grid;grid-template-columns:minmax(4.3em,max-content) minmax(0,1fr);gap:.55em;padding:.42em 0;border-bottom:1px dashed var(--rule)}
#body-wrap #post .party dl :is(dt,dd){margin:0;padding:0}
#body-wrap #post .party dt{color:var(--efu-secondtext)}
#body-wrap #post .party dd .teammate{display:inline;line-height:inherit}
@media(max-width:640px){
 #body-wrap #post .plan-picker nav{grid-template-columns:repeat(4,minmax(0,1fr))}
 #body-wrap #post .plan-picker a{font-size:.84rem}
 #body-wrap #post .party .lineup{column-gap:.28em;margin-inline:-.55em}
 #body-wrap #post .seat .teammate{font-size:clamp(14px,3.82vw,16.5px)}
 #body-wrap #post .seat .carry .teammate{font-size:clamp(13px,3.72vw,16px)}
 #body-wrap #post .party footer{font-size:.88em}
}

)atlas"
R"atlas(

#body-wrap #post .atlas .honor-groups a{display:flex;flex-direction:column;align-items:flex-start;justify-content:center;gap:.16em}
#body-wrap #post .atlas .honor-groups small{font-weight:500;color:var(--efu-secondtext);font-size:.93em}
#body-wrap #post .party .alternates{display:flex;align-items:center;justify-content:center;flex-wrap:wrap;gap:.12em .3em;width:100%;min-width:0;padding-inline:3px}
#body-wrap #post .party .alternates input{display:block;position:absolute;clip-path:inset(50%);width:1px;height:1px;opacity:0}
#body-wrap #post .party .alternates label{display:inline-flex;align-items:center;justify-content:center;gap:.27em;cursor:pointer;min-height:38px;padding:.2em .48em;border-radius:.88em;line-height:1.28;color:var(--efu-secondtext);font-size:.86em;position:relative;text-wrap:balance}
#body-wrap #post .party .alternates input:checked+label{background:color-mix(in srgb,var(--efu-main) 13%,var(--efu-card-bg));color:var(--accent-ink);font-weight:650}
#body-wrap #post .party .alternates input[type=radio]:checked+label:before{display:block;content:"";height:.36em;width:.69em;border:solid currentColor;border-width:0 0 2px 2px;rotate:-45deg;translate:0 -.05em;flex:none}
#body-wrap #post .party .alternates input:focus-visible+label{outline:2px solid var(--accent-ink);outline-offset:1px}
#body-wrap #post .party .alternates a{order:-1;flex-basis:100%;width:100%;margin-bottom:.2em}
#body-wrap #post .party .alternates input:not(:checked)+label+a{display:none}
#body-wrap #post .plan-heading small{margin-left:.53em;font-weight:520}
#body-wrap #post .plan-heading .teammate img{height:54px;width:54px}
#body-wrap #post .plan-picker:has(a:nth-child(12)) nav{grid-template-columns:repeat(auto-fill,minmax(5.4rem,1fr))}
#body-wrap #post .party .seat{border-radius:.92em}
#body-wrap #post .party .seat:is(:hover,:focus-within){background-image:linear-gradient(to bottom,transparent 1%,color-mix(in srgb,var(--efu-card-bg) 46%,transparent),transparent)}
@media(max-width:640px){
 #body-wrap #post .plan-picker:has(a:nth-child(12)) nav{grid-template-columns:repeat(4,minmax(0,1fr))}
 #body-wrap #post .party .alternates label{font-size:clamp(13px,3.58vw,15px);min-height:36px;width:100%;padding:.28em .1em;letter-spacing:0}
 #body-wrap #post .party .alternates input[type=radio]:checked+label:before{width:.5em;height:.24em}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .party .alternates label{transition:background .28s,color .22s,box-shadow .28s}
 #body-wrap #post .party .alternates input[type=radio]:checked+label:before{animation:ink-check .34s ease-out both}
 #body-wrap #post .party .alternates input:checked+label+a{animation:swap-unit .42s var(--ease) both}
 #body-wrap #post .party .alternates input:checked+label+a img{animation:next-face .38s var(--ease)}
 #body-wrap #post .teammate img,#body-wrap #post .plan-picker img{transition:transform .38s var(--ease),filter .42s}
 #body-wrap #post .teammate:is(:hover,:focus-visible) img,#body-wrap #post .plan-picker a:is(:hover,:focus-visible) img{transform:perspective(350px) translateY(-3px) rotateY(-12deg) scale(1.08);filter:drop-shadow(0 .35em .3em #213d5144)}
 #body-wrap #post .plan-picker[open] nav a{animation:slide-selection .39s var(--ease) backwards}
 #body-wrap #post .plan-picker nav a:nth-child(3n+2){animation-delay:.065s}
 #body-wrap #post .plan-picker nav a:nth-child(3n){animation-delay:.12s}
 #body-wrap #post .plan-modes a:after{transition:scale .4s cubic-bezier(.22,1.65,.32,1)}
 #body-wrap #post .plan-modes a[aria-current]:after{animation:tab-draw .42s cubic-bezier(.22,1.65,.32,1)}
 @keyframes slide-selection{from{opacity:0;translate:-.8em 0}}
 @keyframes ink-check{0%{clip-path:inset(0 97% 100% 0)}40%{clip-path:inset(0 80% 0 0)}100%{clip-path:inset(0)}}
 @keyframes swap-unit{from{opacity:.3;translate:-8px 0;filter:blur(1.8px)}}
 @keyframes next-face{from{transform:perspective(340px) translate3d(-6px,-8px,-64px) rotateY(-36deg)}70%{transform:perspective(340px) translateZ(7px) rotateY(5deg)}}
 @supports(animation-timeline:view()){
  #body-wrap #post .plans .party{animation:spread-page linear both;animation-timeline:view(block);animation-range:entry 0% entry 85%}
  @keyframes spread-page{from{opacity:.67;transform:perspective(1200px) translateY(15px) rotateX(-4deg);transform-origin:50% 10%}}
 }
}

)atlas"
R"atlas(

#body-wrap #post .party .alternates .offer-choice+label{background:var(--efu-card-bg);box-shadow:inset 0 0 0 1px var(--rule);padding:.3em .65em;min-height:40px;font-weight:600;color:var(--accent-ink);border-radius:3em;gap:.24em;flex-basis:auto;max-width:100%}
#body-wrap #post .party .alternates .offer-choice:not(:checked)~input[type=radio],
#body-wrap #post .party .alternates .offer-choice:not(:checked)~input[type=radio]+label,
#body-wrap #post .party .alternates .offer-choice:not(:checked)+label span+span,
#body-wrap #post .party .alternates .offer-choice:checked+label span:first-child{display:none}
#body-wrap #post .party .offer-choice+label .ico{width:1em;height:1em}
#body-wrap #post .party .offer-choice:checked+label .ico{rotate:180deg}
#body-wrap #post .party .alternates .offer-choice:checked+label{flex-basis:100%}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .party .offer-choice+label .ico{transition:rotate .32s var(--ease)}
 #body-wrap #post .party .offer-choice:checked+label{animation:option-pill .31s var(--ease)}
 #body-wrap #post .party .offer-choice:checked~input[type=radio]+label{animation:find-item .3s var(--ease)}
 @keyframes option-pill{from{clip-path:inset(0 16% round 2em)}to{clip-path:inset(0 round 2em)}}
}

)atlas"
R"atlas(

#body-wrap #post .priority>div{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,18em),1fr));gap:1em 1.4em}
#body-wrap #post .priority section{padding:.25em 0 .62em;border-bottom:1px dashed var(--rule)}
#body-wrap #post .priority h4{margin:0 0 .32em;font-size:1.04em}
#body-wrap #post .priority dl{line-height:1.86;margin:0;font-size:.94em}
#body-wrap #post .priority dl>div{display:grid;grid-template-columns:minmax(3.6em,max-content) minmax(0,1fr);gap:.72em}
#body-wrap #post .priority dd{margin:0}
#body-wrap #post .priority dt{color:var(--efu-secondtext)}
#body-wrap #post .priority a{color:var(--accent-ink)}

)atlas"
R"atlas(

#body-wrap #post .atlas-stock .family-grades{display:grid;margin:.65rem 0 0;gap:.4em}
#body-wrap #post .atlas-stock .family-grades>div{display:grid;align-items:baseline;grid-template-columns:minmax(3.4em,max-content) 1fr;gap:.65em}
#body-wrap #post .atlas-stock .family-grades dt{font-size:.83em;color:var(--accent-ink);font-weight:670}
#body-wrap #post .atlas-stock .family-grades dd{margin:0;line-height:1.67;font-variant-numeric:tabular-nums}
#body-wrap #post .atlas-stock .family-grades dd:only-child{grid-column:1/-1}
#body-wrap #post .atlas-stock .family-grades>div+div{border-top:1px dotted var(--rule);padding-top:.38em}
#body-wrap #post .atlas .plan-picker+.atlas-pages{margin:.75em 0 .1em}
#body-wrap #post .atlas .atlas-pages+.plans{margin-top:.35em}

)atlas"
R"atlas(

#body-wrap #post .reading-shelf{margin:.65em 0 1.65em}
#body-wrap #post .reading-shelf h2{margin:.15em 0 .65em;font-size:1.45em}
#body-wrap #post .reading-shelf :is(h2,h3) small{font-size:.72em;font-weight:500;color:var(--efu-secondtext)}
#body-wrap #post .reading-shelf>header>nav{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(10em,100%),1fr));gap:.45em 1.4em;font-size:.94em}
#body-wrap #post .reading-shelf>header>nav a{display:flex;align-items:center;gap:.6em;border-bottom:1px solid var(--rule);min-height:43px;padding:0 .27em}
#body-wrap #post .reading-shelf>header>nav a .ico,#body-wrap #post .reading-shelf h3 .ico{color:var(--accent-ink);flex-shrink:0}
#body-wrap #post .reading-shelf>header>nav a:after{content:"↘";font-weight:400;margin-left:auto}
#body-wrap #post .field-notes{scroll-margin-top:88px;margin:2.15em 0 0}
#body-wrap #post .field-notes>header{display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:.2em 1.5em;padding:0 0 .72em;border-bottom:1px solid var(--rule)}
#body-wrap #post .field-notes>header .atlas-links{font-size:.9em;margin:0}
#body-wrap #post .field-notes h3{display:flex;align-items:center;gap:.55em;margin:0;font-size:1.15em}
#body-wrap #post .field-notes:target h3{color:var(--accent-ink)}
#body-wrap #post .field-notes .reference-link{display:flex;align-items:baseline;justify-content:space-between;column-gap:1.7em;color:inherit;font-weight:520;line-height:1.62;padding:.69em .18em;border:0;border-bottom:1px dotted var(--rule);text-align:left;max-width:100%;border-radius:0}
#body-wrap #post .field-notes .reference-link small{display:flex;align-items:center;gap:.45em;flex:none;font-size:.84em;color:var(--efu-secondtext);font-weight:450}
#body-wrap #post .field-notes .reference-link small .ico{font-size:.91em}
#body-wrap #post .field-notes a:is(:hover,:focus-visible) span,#body-wrap #post .field-notes a:is(:hover,:focus-visible) small{color:var(--accent-ink)}
#body-wrap #post .field-notes details{border:0;padding:0}
#body-wrap #post .field-notes details>summary{display:flex;align-items:center;padding:.65em .2em;min-height:44px;font-size:.88em}
@media(max-width:650px){
 #body-wrap #post .reading-shelf>header>nav{grid-template-columns:1fr 1fr;gap:.22em 1em}
 #body-wrap #post .reading-shelf>header>nav a{font-size:.94em;gap:.4em}
 #body-wrap #post .field-notes .reference-link{display:block;padding:.72em .15em}
 #body-wrap #post .field-notes .reference-link small{margin-top:.22em;color:var(--accent-ink)}
 #body-wrap #post .field-notes>header{gap:.5em}
 #body-wrap #post .field-notes>header h3{flex-basis:100%}
}

)atlas"
R"atlas(

@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .reading-shelf>header>nav a{animation:reference-arrive .48s var(--ease) backwards}
 #body-wrap #post .field-notes details[open] .reference-link{animation:reference-arrive .36s var(--ease) backwards}
 #body-wrap #post .reading-shelf :is(a,.ink-title>span):nth-child(2){--read-index:1;animation-delay:45ms}
 #body-wrap #post .reading-shelf :is(a,.ink-title>span):nth-child(3){--read-index:2;animation-delay:90ms}
 #body-wrap #post .reading-shelf :is(a,.ink-title>span):nth-child(4){--read-index:3;animation-delay:135ms}
 #body-wrap #post .reading-shelf :is(a,.ink-title>span):nth-child(5){--read-index:4;animation-delay:180ms}
 #body-wrap #post .reading-shelf :is(a,.ink-title>span):nth-child(6){--read-index:5;animation-delay:225ms}
 #body-wrap #post .field-notes .reference-link .ico{transition:translate .32s var(--ease)}
 #body-wrap #post .field-notes .reference-link:is(:focus-visible,:hover) .ico{translate:2px -2px}
 @keyframes reference-arrive{from{opacity:.52;filter:blur(2px);transform:translateY(.28em)}}
 @supports(animation-timeline:view()){
  #body-wrap #post .reading-shelf .ink-title>span{animation:read-title linear both;animation-timeline:view(block);animation-range:entry calc(8% + var(--read-index,0)*.85em) cover calc(18% + var(--read-index,0)*.85em)}
  @keyframes read-title{from{color:var(--efu-secondtext)}to{color:var(--accent-ink)}}
 }
}

)atlas"
R"atlas(

#body-wrap #post #pagination.pagination-post>div>a{background-color:#193d53;isolation:isolate}
#body-wrap #post #pagination.pagination-post>div>a img.cover{opacity:.77}
#body-wrap #post #pagination.pagination-post>div>a:before{content:"";position:absolute;inset:0;pointer-events:none;z-index:1;background:linear-gradient(var(--shade-to,90deg),#071f38ca,#13334b59)}
#body-wrap #post #pagination.pagination-post .next-post{--shade-to:270deg}
#body-wrap #post #pagination.pagination-post>div>a .pagination-info{z-index:2}
#body-wrap #post .reading-shelf h2 small{margin-left:.4em}
#body-wrap #post .reading-shelf>header:not(:has(nav)) + .field-notes{margin-top:1.25em}
#body-wrap #post .reading-shelf>header:not(:has(nav)) h2{overflow-wrap:anywhere}
#body-wrap #post .reading-shelf>header h2{font-size:1.38em}
#body-wrap #post .source-jump{justify-content:flex-start;text-align:start;gap:.42em 1.35em}
#body-wrap #post .source-jump a{display:block;line-height:1.72}

)atlas"
R"atlas(

#body-wrap #post .field-hint{margin:1.6em 0 1.1em;padding:.18em 1em;border-inline-start:3px solid var(--accent-ink)}
#body-wrap #post .field-hint b{font-size:.86em;color:var(--accent-ink)}
#body-wrap #post .field-hint :is(p,nav){margin:.4em 0;font-size:.96em}
#body-wrap #post .field-hint nav{font-size:.88em}

)atlas"
R"atlas(

#body-wrap #post #evolution{scroll-margin-top:98px}
#body-wrap #post .atlas .stages{position:relative;align-items:center;justify-content:space-evenly;gap:.8em;margin:.78em 0 1.6em}
#body-wrap #post .atlas .stages a[aria-current=step] b{position:relative;border-bottom:0;isolation:isolate}
#body-wrap #post .atlas .stages a[aria-current=step] b:before{content:"";position:absolute;z-index:-1;inset:-.17em -.7em;border:1.6px solid var(--accent-ink);border-right-color:transparent;rotate:-5deg;border-radius:55% 44% 55% 46%}
#body-wrap #post .atlas .stages a[aria-current=step] b:after{content:"";position:absolute;inset:-.24em -.6em -.12em -.9em;border-block:1px solid transparent;border-top-color:var(--accent-ink);border-radius:50%;rotate:-8deg}
#body-wrap #post .atlas .stage-compare[hidden],#body-wrap #post .atlas .stage-compare [hidden]{display:none}
#body-wrap #post .stage-compare{position:relative;margin:.7em auto 2em;width:min(100%,590px);isolation:isolate}
#body-wrap #post .stage-compare :is(header,header>div,nav){display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:.12em .75em;font-size:.93em}
#body-wrap #post .stage-compare header>div{gap:.35em}
#body-wrap #post .stage-compare header label{display:inline-grid;place-items:center;cursor:pointer;min-height:41px;min-width:4.5em;font-variant-numeric:tabular-nums;border-bottom:2px solid transparent}
#body-wrap #post .stage-compare header input:checked+label{border-color:var(--accent-ink);color:var(--accent-ink);font-weight:700}
#body-wrap #post .stage-compare header input:focus-visible+label{outline:2px solid var(--accent-ink)}
#body-wrap #post .stage-compare nav a{min-height:42px;display:flex;align-items:center}
#body-wrap #post .stage-compare small{display:block;font-size:.83em;text-align:center;color:var(--efu-secondtext)}
#body-wrap #post .stage-slit{position:relative;isolation:isolate;height:clamp(175px,48vw,222px);margin:.62em 0 0;border-radius:1em;overflow:hidden;background:var(--wash)}
#body-wrap #post .stage-slit:before{content:"";position:absolute;inset:0;background:var(--valley) center 55%/cover;opacity:.46;z-index:-1}
#body-wrap #post .stage-slit img{position:absolute;inset:0;margin:0;max-width:none;width:100%;height:100%;object-fit:contain;filter:drop-shadow(1px 7px 5px #132e5650);padding:10px}
#body-wrap #post .stage-slit .earlier{clip-path:inset(0 calc(100% - var(--cut)) 0 0)}
#body-wrap #post .stage-slit .later{clip-path:inset(0 0 0 var(--cut));background:linear-gradient(to left,#a69ddd4d,transparent)}
#body-wrap #post .stage-slit i{position:absolute;top:50%;left:clamp(17px,var(--cut),100% - 17px);translate:-50% -50%;border-radius:50%;background:#fff;color:#133350;font:600 19px/1 system-ui;display:grid;place-items:center;width:32px;height:32px;box-shadow:0 4px 18px #09275439}
#body-wrap #post .stage-slit:after{content:"";pointer-events:none;position:absolute;top:0;bottom:0;left:var(--cut);width:1px;background:white;mask-image:linear-gradient(#fff calc(50% - 16px),transparent calc(50% - 16px),transparent calc(50% + 16px),#fff calc(50% + 16px))}
#body-wrap #post .stage-slit input[type=range]{position:absolute;inset:0;z-index:2;opacity:0;cursor:ew-resize;width:100%;height:100%;padding:0;margin:0;touch-action:pan-y}
#body-wrap #post .stage-slit:has(:focus-visible){outline:2px solid var(--accent-ink);outline-offset:3px}

)atlas"
R"atlas(

@media(max-width:790px){
 #body-wrap #post .atlas .stages{display:grid;gap:.35em;justify-content:stretch}
 #body-wrap #post .atlas .stages>a{display:flex;align-items:center;gap:.8em;max-width:none;text-align:left}
 #body-wrap #post .atlas .stages>a>img{width:60px;height:60px}
 #body-wrap #post .atlas .stages .atlas-cost{display:flex;max-width:none;align-items:baseline;flex-wrap:wrap;padding-left:5.35em;gap:.18em .75em;text-align:left;line-height:1.6;font-size:.86em;position:relative;min-height:2.25em}
 #body-wrap #post .atlas .stages .atlas-cost>strong{position:absolute;top:50%;left:30px;translate:-50% -50%;rotate:90deg}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .atlas .stages a[aria-current=step] b:before{animation:ink-stroke .7s .12s var(--ease) backwards}
 #body-wrap #post .atlas .stages a[aria-current=step] b:after{animation:ink-stroke .4s .55s ease-out backwards}
 #body-wrap #post .atlas .stages a[aria-current=step] img{animation:stage-on .52s var(--ease)}
 #body-wrap #post .stage-slit i{transition:scale .25s var(--ease)}
 #body-wrap #post .stage-slit:active i{scale:1.15}
 @keyframes ink-stroke{from{clip-path:polygon(0 0,0 0,0 100%,0 100%)}to{clip-path:polygon(0 0,100% 0,100% 100%,0 100%)}}
 @keyframes stage-on{from{scale:.88;opacity:.7}70%{scale:1.05}to{scale:1}}
}

)atlas"
R"atlas(

@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .field-map>div a.near::before{
   inset:-5px;pointer-events:none;rotate:var(--bearing);
   background:conic-gradient(from 0deg,transparent 12deg,#ffedac 90deg,transparent 147deg);
   mask:radial-gradient(farthest-side,transparent 77%,black 83% 94%,transparent 100%);
   animation:shore-wake .59s ease-out var(--lag) both
 }
 @keyframes shore-wake{from{opacity:0;transform:translateX(-7px) scale(.63)}32%{opacity:1}to{opacity:0;transform:translateX(6px) scale(1.32)}}
}
)atlas"
R"atlas(
.journey-page{position:relative;isolation:isolate}
#body-wrap #post .atlas .journey-title{align-items:center;margin:16px 0 10px;gap:8px 21px}
#body-wrap #post .journey-title h2{font:700 clamp(24px,4cqi,34px)/1.32 var(--round);margin:.2em 0}
#body-wrap #post .journey-title small{font:500 13px/1.5 var(--book);color:var(--efu-secondtext)}
#body-wrap #post .journey-title :is(.atlas-meta,.atlas-links){margin:0}
#body-wrap #post .journey-title .atlas-media{width:clamp(70px,18%,126px);flex:none}
#body-wrap #post .journey-title .atlas-media img{object-fit:contain;max-width:100%;height:auto}
#body-wrap #post .journey-page h3{
 margin:22px 0 0;padding:.55rem 0;font:650 17px/1.5 var(--round);
 color:var(--accent-ink);border-bottom:1px solid var(--cut);overflow-wrap:anywhere
}
#body-wrap #post .journey-page dl{margin:0;display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,285px),1fr));column-gap:22px}
#body-wrap #post .journey-page dl>div{
 display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;min-width:0;
 padding:8px 3px;border-bottom:1px dashed var(--cut);gap:3px 14px;min-height:46px;line-height:1.5
}
#body-wrap #post .journey-page dt{font:550 15px/1.5 var(--book);min-width:0;margin:0;overflow-wrap:anywhere;display:flex;align-items:center;gap:6px 12px;flex-wrap:wrap}
#body-wrap #post .journey-page dd{margin:0;font:550 15px/1.6 var(--book);color:var(--efu-fontcolor);font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
#body-wrap #post .journey-page dt a{display:inline-flex;gap:7px;min-height:34px;align-items:center;line-height:1.4}
#body-wrap #post .journey-page dt img{margin:0;padding:0;object-fit:contain;flex:none;width:36px;height:36px;border-radius:0;background:none}
#body-wrap #post .journey-page .journey-pet dt img{width:45px;height:45px}
#body-wrap #post .journey-page:not(.journey-tiers) dt a{color:var(--accent-ink);min-height:40px}
#body-wrap #post .journey-page:not(.journey-tiers) dt a:not(:last-child),#body-wrap #post .journey-page:not(.journey-tiers) dt a:only-child{border-bottom:1px dotted color-mix(in srgb,currentColor 36%,transparent)}
#body-wrap #post .journey-page:not(.journey-tiers) dt a:is(:hover,:focus-visible){border-color:currentColor}
#body-wrap #post .journey-page .teammate{display:inline-flex;flex-direction:row;width:auto;max-width:100%;gap:8px}
#body-wrap #post .journey-tiers dl{display:flex;flex-wrap:wrap;gap:0}
#body-wrap #post .journey-tiers dl>div{
 flex:1 1 25%;flex-direction:column;justify-content:center;gap:2px 9px;padding:14px 6px;
 background:linear-gradient(110deg,transparent,var(--wash) 55%,transparent)
}
#body-wrap #post .journey-tiers dt{color:var(--accent-ink);font:700 19px/1 var(--round)}
#body-wrap #post .journey-tiers dd{font-size:13px}
#body-wrap #post .journey-tiers dd:empty{display:none}
#body-wrap #post .journey-more{padding:.8em 0;border-block:1px solid var(--cut)}
#body-wrap #post .journey-more .atlas-links{margin:4px 0 0}
#body-wrap #post .journey-neighbors{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,192px),1fr));gap:2px 15px}
#body-wrap #post .journey-neighbors a{display:flex;justify-content:space-between;align-items:center;padding:5px;gap:4px 10px;flex-wrap:wrap;min-height:40px}
#body-wrap #post .journey-neighbors small{color:var(--efu-secondtext);font-variant-numeric:tabular-nums}
#body-wrap #post :is(.journey-jump,.journey-sources) a{display:inline-flex;min-height:36px;align-items:center;line-height:1.4;gap:5px}
#body-wrap #post .journey-jump{gap:.24rem 1.2rem;font-size:14px}
#body-wrap #post .journey-jump a[aria-current]{font-weight:750;text-decoration:underline;text-underline-offset:5px}
#body-wrap #post .journey-page dl>div:is(:hover,:focus-within),
#body-wrap #post .journey-neighbors a:is(:hover,:focus-visible){background:var(--wash)}
@container(max-width:440px) {
 #body-wrap #post .journey-tiers dl>div{flex-basis:33%}
 #body-wrap #post .journey-tiers dd{font-size:12px}
 #body-wrap #post .journey-page :is(dt,dd){font-size:14px}
 #body-wrap #post .atlas .journey-title{gap:8px 13px}
}
@container(max-width:350px){
 #body-wrap #post .journey-tiers dl>div{flex-basis:50%}
}
@media(prefers-reduced-motion:no-preference) {
 #body-wrap #post .journey-page dl>div{transition:background .25s}
 #body-wrap #post .journey-page dt img{transition:transform .3s var(--ease)}
 #body-wrap #post .journey-page dl>div:is(:hover,:focus-within) dt img{transform:translateY(-2px) rotate(-5deg) scale(1.1)}
 #body-wrap #post .journey-tiers dl>div{animation:reference-arrive .43s var(--ease) both}
 #body-wrap #post .journey-tiers dl>div:nth-child(even){animation-delay:.07s}
}
)atlas"
R"atlas(
#body-wrap #post .atlas img.missing,#body-wrap #post .atlas .atlas-media:has(>img.missing:only-child){display:none!important}
#body-wrap #post .atlas .atlas-nav{
 display:grid;grid-template-columns:repeat(6,minmax(0,1fr));gap:.35rem 0;isolation:isolate;position:relative;
 padding-bottom:.45rem
}
#body-wrap #post .atlas .atlas-nav input[type=radio]{
 position:absolute;inline-size:1px;block-size:1px;top:22px;left:50%;margin:0;
 padding:0;opacity:0;clip-path:inset(50%);pointer-events:none
}
#body-wrap #post .atlas .atlas-nav label{
 position:relative;display:grid;place-items:center;min-height:44px;padding:.2em 0;
 font:600 clamp(14px,3cqi,17px)/1.45 var(--round);cursor:pointer;color:var(--efu-secondtext);
 background:var(--wash);isolation:isolate;touch-action:manipulation
}
#body-wrap #post .atlas-nav label:first-of-type{border-radius:13px 0 0 13px}
#body-wrap #post .atlas-nav label:last-of-type{border-radius:0 13px 13px 0}
#body-wrap #post .atlas-nav input[type=radio]+label::before{display:none}
#body-wrap #post .atlas-nav input[type=radio]+label span{
 display:grid;place-items:center;min-height:38px;align-self:stretch;width:calc(100% - 6px);border-radius:10px
}
#body-wrap #post .atlas .atlas-nav input:focus-visible+label{outline:2px solid var(--accent-ink);outline-offset:2px;border-radius:12px;z-index:2}
#body-wrap #post .atlas .atlas-nav input:checked+label{color:var(--efu-card-bg)}
#body-wrap #post .atlas-nav input:checked+label span{background:var(--accent-ink)}
#body-wrap #post .atlas-nav .shelf{display:none;grid-column:1/-1;gap:.14em 1.25em;flex-wrap:wrap;align-items:center}
#body-wrap #post .atlas-nav :is(#shelf-0:checked~.shelf-0,#shelf-1:checked~.shelf-1,#shelf-2:checked~.shelf-2,
 #shelf-3:checked~.shelf-3,#shelf-4:checked~.shelf-4,#shelf-5:checked~.shelf){display:flex}
#body-wrap #post .atlas-nav #shelf-5:checked~.shelf+.shelf{border-top:1px dashed var(--cut)}
#body-wrap #post .atlas .journey-jump{max-width:100%;flex-wrap:wrap;gap:0 1.1em;padding:3px 0 5px;font-size:15px}
#body-wrap #post .atlas .journey-jump a{min-height:44px;display:inline-flex;align-items:center}
#body-wrap #post .atlas .journey-filter summary{cursor:pointer;font-size:15px;color:var(--accent-ink)}
#body-wrap #post .journey-page.journey-tiers dl>div{position:relative;flex-basis:16.666%}
#body-wrap #post .journey-page.journey-tiers dt a:after{content:"";position:absolute;inset:0}
#body-wrap #post .journey-page.journey-tiers dl>div:has(a):is(:hover,:focus-within){color:var(--accent-ink);background:var(--wash);box-shadow:inset 0 -2px}
#body-wrap #post .journey-page.journey-tiers dd{pointer-events:none}
#body-wrap #post .atlas .journey-title .atlas-media+div{flex:1 1 55%}
#body-wrap #post .journey-page:has(dl>div:nth-child(5)) h3{
 position:sticky;top:60px;z-index:1;isolation:isolate;background:var(--efu-card-bg);
 box-shadow:0 9px 9px -10px var(--rule)
}
@container(max-width:710px){#body-wrap #post .journey-page.journey-tiers dl>div{flex-basis:33.333%}}
@container(max-width:305px){#body-wrap #post .journey-page.journey-tiers dl>div{flex-basis:50%}}
#body-wrap #post .journey-tiers dt a{display:inline-flex;padding:.3em .85em;min-height:38px;align-items:center}
@container(max-width:550px){
 #body-wrap #post .atlas .atlas-nav .shelf{gap:.12rem 0}
 #body-wrap #post .atlas .atlas-nav .shelf a{flex:0 1 25%;position:relative;min-width:0;font-size:clamp(13px,4.1cqi,16px);text-align:center;justify-content:center;white-space:normal}
}
@container(max-width:300px){#body-wrap #post .atlas .atlas-nav .shelf a{flex-basis:33.333%}}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .atlas-nav label span{transition:background-color .25s}
 #body-wrap #post .atlas .atlas-nav label{transition:color .27s,background .27s}
 #body-wrap #post .atlas-nav label:hover{background:var(--rule)}
 #body-wrap #post .atlas-nav input:checked+label span{animation:shelf-ink .36s var(--ease) both}
 #body-wrap #post .atlas-nav .shelf a{animation:reference-arrive .32s var(--ease) both}
 #body-wrap #post .atlas-nav .shelf a:nth-of-type(2n){animation-delay:35ms}
 #body-wrap #post .atlas-nav .shelf a:nth-of-type(3n){animation-delay:65ms}
}
@keyframes shelf-ink{from{filter:blur(3px);letter-spacing:.05em;opacity:.7}to{filter:none;letter-spacing:normal;opacity:1}}
)atlas"
R"atlas(
#body-wrap #post .atlas .level-links{
 display:flex;align-items:stretch;gap:4px;position:relative;flex-wrap:wrap;margin-block:1.1rem .45rem;
}
#body-wrap #post .level-links a{
 display:grid;align-content:center;justify-items:center;min-height:52px;padding:5px 8px;
 font:580 16px/1.35 var(--round);flex:1 1 48px;color:var(--efu-fontcolor);border-bottom:2px solid transparent;
 text-decoration:none;position:relative
}
#body-wrap #post .level-links a:not(:has(b)){flex:0 1 auto;padding-inline:0 1em;font-size:15px}
#body-wrap #post .level-links a small{font-size:12px;font-weight:550;font-variant-numeric:tabular-nums}
#body-wrap #post .level-links a:is([aria-current],:hover,:focus-visible){color:var(--accent-ink);border-color:currentColor;background:linear-gradient(0deg,var(--wash),transparent)}
#body-wrap #post .level-links a[aria-current] b{font-weight:800}
#body-wrap #post .atlas .level-links+p{font:510 14px/1.7 var(--book)}
#body-wrap #post .atlas .level-links+p a{display:inline-flex;padding:.2em .45em;text-decoration:underline;text-underline-offset:.25em}
@container(max-width:520px){
 #body-wrap #post .level-links a:not(:has(b)){flex-basis:100%;justify-items:start;min-height:40px}
 #body-wrap #post .level-links a{flex-basis:13%;padding-inline:1px}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .level-links a b{transition:translate .28s var(--ease)}
 #body-wrap #post .level-links a:is(:hover,:focus-visible) b{translate:0 -3px}
 #body-wrap #post .level-links [aria-current] b{animation:stage-on .4s var(--ease)}
}
)atlas"
R"atlas(
#body-wrap #post .compare-levels{margin-block:.8rem 1.1rem;border-color:var(--rule)}
#body-wrap #post .compare-levels summary{font-size:16px;min-height:48px}
#body-wrap #post .compare-levels .level-grid{
 max-width:100%;max-height:min(68svh,40rem);isolation:isolate;
 overflow:auto;position:relative;scroll-snap-type:x proximity;scroll-padding:59px 0 0 144px;
 scrollbar-width:thin;scrollbar-color:var(--rule) transparent;
 border-radius:11px;background:var(--efu-card-bg);perspective:1100px
}
#body-wrap #post .atlas .level-grid:focus-visible{outline:2px solid var(--accent-ink);outline-offset:4px}
#body-wrap #post .atlas .level-grid table{display:table;width:100%;border-collapse:separate;border-spacing:0;margin:0;
 table-layout:auto;overflow:visible;color:var(--efu-fontcolor);border:none;background:var(--efu-card-bg)}
#body-wrap #post .atlas .level-grid tr{display:table-row;border:none;background:none}
#body-wrap #post .atlas .level-grid :is(th,td){
 display:table-cell;padding:.32rem;font:550 14px/1.48 var(--book);font-variant-numeric:tabular-nums;
 border:0;border-block-end:1px solid var(--rule);white-space:nowrap;text-align:center;vertical-align:middle;
 color:inherit;min-width:79px;scroll-snap-align:start;background-color:var(--efu-card-bg)
}
#body-wrap #post .atlas .level-grid thead th{
 position:sticky;top:0;z-index:3;background:color-mix(in srgb,var(--accent-ink) 8%,var(--efu-card-bg));font-weight:700
}
#body-wrap #post .atlas .level-grid tr>:first-child{
 position:sticky;left:0;text-align:left;z-index:2;padding-inline:.6rem;
 width:142px;max-width:156px;min-width:115px;overflow-wrap:anywhere;white-space:normal;
 box-shadow:9px 0 12px -13px #0c263c66;scroll-snap-align:none
}
#body-wrap #post .atlas .level-grid thead th:first-child{z-index:4}
#body-wrap #post .atlas .level-grid a{display:grid;align-content:center;min-height:43px;text-decoration:none;color:inherit}
#body-wrap #post .atlas .level-grid thead th a{font-size:12px}
#body-wrap #post .atlas .level-grid thead th a b{font-size:17px;line-height:1.25;color:inherit}
#body-wrap #post .atlas .level-grid thead th:has([aria-current]){
 background:var(--accent-ink);color:var(--efu-card-bg)
}
#body-wrap #post .atlas .level-grid tbody th a{display:flex;align-items:center;gap:6px;line-height:1.38}
#body-wrap #post .atlas .level-grid th img{margin:0;flex:none;height:32px;width:32px;object-fit:contain}
#body-wrap #post .atlas .level-grid small{display:block;opacity:.86;font-size:12px;color:inherit}
#body-wrap #post .atlas .level-grid tbody tr:is(:hover,:focus-within)>*{
 background:color-mix(in srgb,var(--accent-ink) 7%,var(--efu-card-bg))
}
#body-wrap #post .atlas .level-grid td:is(:hover,:focus-within) a{
 background:var(--accent-ink);color:var(--efu-card-bg);border-radius:7px;
 box-shadow:0 9px 14px -7px #12272d54,0 -1px 1px #ffffff40 inset
}
#body-wrap #post .atlas .journey-page dl>div[id]{scroll-margin-top:134px}
#body-wrap #post .atlas .journey-page dl>div:target{
 background:var(--wash);box-shadow:inset 3px 0 var(--accent-ink);padding-inline:9px
}
@container(max-width:445px){
 #body-wrap #post .atlas .level-grid tr>:first-child{width:113px;max-width:116px;min-width:100px;font-size:13px;padding-inline:6px}
 #body-wrap #post .atlas .level-grid tr>:first-child a{flex-direction:column;align-items:flex-start;gap:1px}
 #body-wrap #post .compare-levels .level-grid{scroll-padding-inline-start:116px}
 #body-wrap #post .atlas .level-grid :is(th,td){min-width:70px}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .atlas .level-grid tbody td a{transition:transform .27s var(--ease),background-color .25s,color .25s,box-shadow .25s}
 #body-wrap #post .atlas .level-grid tbody tr:is(:hover,:focus-within) th img{transform:translateZ(16px) rotate(-4deg) scale(1.09)}
 #body-wrap #post .atlas .level-grid tbody tr th img{transition:transform .36s var(--ease)}
 #body-wrap #post .atlas .level-grid td:is(:hover,:focus-within) a{transform:perspective(400px) translateZ(18px) rotateX(-7deg)}
}
)atlas"
R"atlas(
#body-wrap #post .atlas-finder :where(#finder-height,[for=finder-height]){display:none}
@media(max-width:680px) {
 #body-wrap #post .atlas-finder{
  --sheet-height:55dvh;height:clamp(38dvh,calc(var(--sheet-height) + var(--sheet-y,0px)),92dvh);max-height:92dvh;
  padding-block-start:0;scroll-padding-top:91px
 }
 #body-wrap #post .atlas-finder:has(#finder-height:checked){--sheet-height:88dvh}
 #body-wrap #post .atlas-finder header{
  position:sticky;z-index:5;top:0;background:var(--efu-card-bg);margin:0 0 .7rem;
  display:grid;grid-template-columns:minmax(0,1fr) auto;align-items:center;gap:0 .2em;
  box-shadow:0 10px 11px -10px var(--efu-card-bg)
 }
 #body-wrap #post .atlas-finder #finder-height{
  display:block;position:absolute;inline-size:1px;block-size:1px;padding:0;opacity:0;top:1.1em;left:50%
 }
 #body-wrap #post .atlas-finder header h2{font-size:clamp(16px,5vw,20px)}
 #body-wrap #post .atlas-finder [for=finder-height]{
  display:grid;grid-column:1/-1;place-content:center;min-height:42px;grid-template-columns:auto auto;
  gap:0 .65em;align-items:center;cursor:ns-resize;color:var(--efu-secondtext);
  touch-action:pan-x pinch-zoom;user-select:none;-webkit-user-select:none;isolation:isolate
 }
 #body-wrap #post .atlas-finder [for=finder-height]::before{
  display:block;content:"";width:48px;height:5px;border-radius:5px;border:none;margin:0;
  background:var(--accent-ink);opacity:.56
 }
 #body-wrap #post .atlas-finder #finder-height:focus-visible+label{outline:2px solid var(--accent-ink);outline-offset:-2px}
 #body-wrap #post .atlas-finder [for=finder-height] span{font:550 13px/1.45 var(--round);grid-area:1/2}
 #body-wrap #post .atlas-finder #finder-height:checked+label span:first-child,
 #body-wrap #post .atlas-finder #finder-height:not(:checked)+label span:last-child{opacity:0}
}
@media(max-width:680px) and (prefers-reduced-motion:no-preference){
 #body-wrap #post .atlas-finder:not(.resizing){transition:height .41s cubic-bezier(.2,.83,.23,1)}
 #body-wrap #post .atlas-finder [for=finder-height] span{transition:opacity .34s ease,filter .35s,scale .35s}
 #body-wrap #post .atlas-finder #finder-height:checked+label span:first-child,
 #body-wrap #post .atlas-finder #finder-height:not(:checked)+label span:last-child{filter:blur(4px);scale:.89}
 #body-wrap #post .atlas-finder [for=finder-height]::before{transition:width .23s var(--ease)}
 #body-wrap #post .atlas-finder.resizing [for=finder-height]::before{width:72px}
}
)atlas"
R"atlas(
/* Snap to full quantities. A clipped digit changes the reported drop. */
#body-wrap #post .atlas .level-grid{container:prizes / inline-size}
#body-wrap #post .atlas .level-grid[data-columns="2"]{--total:2}
#body-wrap #post .atlas .level-grid[data-columns="3"]{--total:3}
#body-wrap #post .atlas .level-grid[data-columns="4"]{--total:4}
#body-wrap #post .atlas .level-grid[data-columns="5"]{--total:5}
#body-wrap #post .atlas .level-grid[data-columns="6"]{--total:6}
@container(max-width:648px){
 #body-wrap #post .atlas .compare-levels .level-grid{scroll-snap-type:x mandatory;scroll-padding-inline-start:104px}
}
@container prizes (max-width:648px) {
 #body-wrap #post .atlas .level-grid table{
  --fit:6;table-layout:fixed;max-width:none;width:100%;min-width:calc(104px + (100cqi - 104px) / var(--fit) * var(--total,6))
 }
 #body-wrap #post .atlas .level-grid table tr>:is(td,th){box-sizing:border-box;min-width:0;padding-inline:3px;font-size:13px}
 #body-wrap #post .atlas .level-grid table tr>:first-child{width:104px;min-width:104px;max-width:104px;padding-inline:6px}
}
@container prizes (max-width:568px){#body-wrap #post .atlas .level-grid table{--fit:5}}
@container prizes (max-width:493px){#body-wrap #post .atlas .level-grid table{--fit:4}}
@container prizes (max-width:419px){#body-wrap #post .atlas .level-grid table{--fit:3}}
@container prizes (max-width:331px){#body-wrap #post .atlas .level-grid table{--fit:2}}
@container prizes (max-width:248px){#body-wrap #post .atlas .level-grid table{--fit:1}}

/* Native scroll in the popover exposes search. No document gesture, forced
   keyboard, request or focus change. */
@media(max-width:680px) and (prefers-reduced-motion:no-preference) {
 @supports(animation-timeline:scroll()) {
  #body-wrap #post .atlas-finder:popover-open .finder-entry:not(:focus-within){
    animation:lower-search linear both;animation-timeline:scroll(nearest block);animation-range:0 52px
  }
  @keyframes lower-search{from{opacity:1;translate:0 0}65%{opacity:.6;translate:0 -5px}to{opacity:.12;translate:0 -14px}}
 }
}
)atlas"
R"atlas(
/* A single illustrated equipment leaf. Five source grades share a keyboard
   radio group. Each keeps its own published progression and cap. */
#body-wrap #post .gear-growth{margin:1.4rem 0;font-variant-numeric:tabular-nums;isolation:isolate}
#body-wrap #post .gear-growth header{display:flex;align-items:baseline;gap:.3rem 1.5rem;flex-wrap:wrap;justify-content:space-between;margin-block-end:.8rem}
#body-wrap #post .gear-growth header h3{margin:0}
#body-wrap #post .gear-growth header a{font:600 13px/1.7 var(--book)}
#body-wrap #post .forge-face{position:relative;display:flex;gap:2%;align-items:start}
#body-wrap #post .forge-face>img{width:24%;margin:0;height:auto;max-height:242px;object-fit:contain;
 filter:drop-shadow(3px 8px 8px #16354435);transform-origin:center;align-self:start}
#body-wrap #post .forge-face:has(>img):before{content:'';position:absolute;inset:0 auto auto 0;z-index:-1;
 width:25%;aspect-ratio:1;background:radial-gradient(closest-side,color-mix(in srgb,var(--accent-ink) 14%,transparent),transparent)}
#body-wrap #post .temper{width:100%;min-width:0;display:grid;grid-template-columns:repeat(5,1fr);align-items:start}
#body-wrap #post .temper input[type=radio]{position:absolute;opacity:0;width:1px;height:1px;inset:6px 0 auto;margin:0}
#body-wrap #post .temper label{cursor:pointer;display:grid;place-items:center;padding:0;text-align:center;min-height:44px;
 font:650 15px/1.42 var(--book);color:inherit;position:relative;border-bottom:1px solid var(--rule)}
#body-wrap #post .temper input:focus-visible+label{outline:2px solid var(--accent-ink);outline-offset:-2px}
#body-wrap #post .temper input:checked+label{color:var(--accent-ink);background:linear-gradient(0deg,color-mix(in srgb,var(--accent-ink) 10%,transparent),transparent)}
#body-wrap #post .temper label:after{content:"";height:2px;background:currentColor;position:absolute;inset:auto 0 -1px;transform:scaleX(0)}
#body-wrap #post .temper input:checked+label:after{transform:scaleX(1)}
#body-wrap #post .temper-sheet{display:none;grid-column:1/-1;min-width:0}
#body-wrap #post .temper :is(#temper-0:checked~#steps-0,#temper-1:checked~#steps-1,#temper-2:checked~#steps-2,
 #temper-3:checked~#steps-3,#temper-4:checked~#steps-4){display:block}
#body-wrap #post .temper-sheet dl{margin:.58rem 0;display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,190px),1fr));gap:.45rem 1.2rem}
#body-wrap #post .temper-sheet :is(dt,dd){margin:0;padding:0;color:inherit;font-size:15px;text-align:left}
#body-wrap #post .temper-sheet dd{font-size:17px;font-weight:550}
#body-wrap #post .temper-sheet dd strong{font:720 20px/1.4 var(--book);color:var(--accent-ink)}
#body-wrap #post .atlas .forge-values{margin:.38rem 0}
#body-wrap #post .atlas .forge-values>div{overflow:auto;max-height:min(475px,54vh);scroll-padding-top:50px}
#body-wrap #post .atlas .forge-values table{display:table;width:100%;table-layout:fixed;border-collapse:separate;border-spacing:0;margin:0}
#body-wrap #post .atlas .forge-values tr{display:table-row}
#body-wrap #post .atlas .forge-values :is(td,th){display:table-cell;text-align:center;vertical-align:middle;
 font:550 15px/1.45 var(--book);font-variant-numeric:tabular-nums;padding:.65rem .2rem;white-space:normal;
 color:inherit;background:transparent;border:0;border-bottom:1px solid var(--rule);overflow-wrap:anywhere}
#body-wrap #post .atlas .forge-values thead th{position:sticky;top:0;z-index:1;background:var(--efu-card-bg);font-weight:740}
#body-wrap #post .atlas .forge-values :is(td,th):first-child{width:22%}
#body-wrap #post .atlas .forge-values tbody tr:hover>*{background:color-mix(in srgb,var(--accent-ink) 10%,transparent);color:var(--accent-ink)}
#body-wrap #post .atlas .forge-members{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,168px),1fr));gap:.5rem 1rem;margin:1rem 0 1.6rem}
#body-wrap #post .atlas .forge-members a{display:flex;min-width:0;gap:7px;align-items:center;font:620 15px/1.42 var(--book);min-height:54px;
 text-decoration:none;border:0;color:inherit}
#body-wrap #post .atlas .forge-members a:is(:hover,:focus-visible){color:var(--accent-ink)}
#body-wrap #post .atlas .forge-members small{display:block;font-size:13px;opacity:.82}
#body-wrap #post .atlas .forge-members img{flex:none;width:48px;height:48px;object-fit:contain;margin:0}
@container(max-width:570px){
 #body-wrap #post .forge-face{display:block}
 #body-wrap #post .forge-face>img{position:absolute;right:0;top:55px;z-index:-1;width:27%;height:110px}
 #body-wrap #post .forge-face:has(>img):before{inset:55px 0 auto auto}
 #body-wrap #post .forge-face:has(>img) dl{grid-template-columns:1fr;min-height:118px;width:71%;align-content:center}
 #body-wrap #post .temper-sheet dd{font-size:15px}
 #body-wrap #post .temper-sheet dd strong{font-size:17px}
 #body-wrap #post .atlas .forge-values :is(td,th){font-size:14px}
 #body-wrap #post .temper label{font-size:14px}
 #body-wrap #post .atlas .forge-members{grid-template-columns:repeat(2,minmax(0,1fr));gap:.45rem}
 #body-wrap #post .atlas .forge-members img{width:39px;height:39px}
 #body-wrap #post .atlas .forge-members a{gap:4px;font-size:14px}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .temper label:after,#body-wrap #post .atlas .forge-members img{transition:transform .32s var(--ease)}
 #body-wrap #post .temper-sheet dl div{animation:turn-grade .39s var(--ease) both}
 #body-wrap #post .temper-sheet dl div+div{animation-delay:.06s}
 #body-wrap #post .atlas .forge-members a:is(:hover,:focus-visible) img{transform:perspective(330px) rotateY(-14deg) rotateZ(-5deg) translateZ(22px)}
 #body-wrap #post .forge-face>img{transition:transform .64s var(--ease)}
 #body-wrap #post .forge-face:is(:hover,:focus-within)>img{transform:perspective(480px) rotateY(-13deg) rotateZ(-5deg) translateZ(19px)}
 @keyframes turn-grade{from{opacity:.3;transform:perspective(420px) rotateX(-18deg) translateY(7px)}}
}
)atlas"
R"atlas(
/* Game art and query feedback only while waiting for actual work. */
@media(prefers-reduced-motion:no-preference) {
 #body-wrap #post img.unfolding-image{
   background:linear-gradient(108deg,transparent 25%,var(--rule) 48%,transparent 69%) 115% 0/290% 100% no-repeat;
   animation:waiting-art 1.45s ease-in-out .22s 3
 }
 @keyframes waiting-art{from{background-position:115% 0}to{background-position:-15% 0}}
 #body-wrap #post form button:has(.turning-page){position:relative;isolation:isolate}
 #body-wrap #post form button .turning-page,#body-wrap #post form button .turning-page:before,
 #body-wrap #post form button .turning-page:after{
   display:block;position:absolute;inset:auto auto 3px calc(50% - 1.5px);width:3px;height:3px;padding:0;
   border-radius:50%;background:currentColor;pointer-events:none;animation:waiting-query .89s ease-in-out 9
 }
 #body-wrap #post form button .turning-page:before,#body-wrap #post form button .turning-page:after{
   content:'';bottom:0;left:-8px;animation-delay:-.15s
 }
 #body-wrap #post form button .turning-page:after{left:8px;animation-delay:.15s}
 @keyframes waiting-query{0%,68%,100%{scale:.82}32%{scale:1.27;translate:0 -2px}}
 body .dock details>div.lit,#body-wrap #post .atlas-finder.lit{
   background-image:radial-gradient(ellipse 180px 90px at var(--mx) var(--my),color-mix(in srgb,var(--accent-ink) 12%,transparent),transparent),
     radial-gradient(ellipse 153px 84px at calc(var(--mx) + 12px) calc(var(--my) - 6px),#c29c671d,transparent);
   box-shadow:inset 0 1px 1px #fff6,inset 0 -1px 1px #43566f25,0 8px 38px #132b401e;
   backdrop-filter:blur(21px) saturate(1.28)
 }
 #body-wrap #post .forge-face.lit>img{
    transform:perspective(480px) rotateX(var(--rx)) rotateY(var(--ry)) rotateZ(-4deg) translateZ(23px)
 }
 #body-wrap #post .post-content:has(.plans.layered){overflow:clip}
 #body-wrap #post .plans.layered{position:relative;isolation:isolate;--fold:min(115px,13svh)}
 #body-wrap #post .plans.layered .page-track{display:block;view-timeline:--folding block}
 #body-wrap #post .plans.layered .page-track:not(:last-child){
   margin-bottom:calc(1.2rem - var(--fold))
 }
 #body-wrap #post .plans.layered .page-track:not(:last-child)::after{
   content:'';display:block;height:var(--fold);pointer-events:none
 }
 #body-wrap #post .plans .page-track .party{padding:1.1rem .65rem .85rem;border-top:1px solid transparent}
 #body-wrap #post .plans.layered .party{
   position:sticky;top:74px;background-color:var(--efu-card-bg);
   background-image:linear-gradient(162deg,var(--wash),transparent 32%);
   border-radius:17px 17px 0 0;border-top:1px solid var(--rule);
   box-shadow:0 -8px 16px -14px #16262e80;margin-bottom:0;
   animation:none;transform-origin:50% 0;transition:scale .38s var(--ease);isolation:auto;
   scroll-margin-top:88px
 }
 #body-wrap #post .plans.layered .party:has(:focus-visible){z-index:9}
 @supports(animation-timeline:view()){
  #body-wrap #post .plans.layered .page-track:not(:last-child) .party:not(:focus-within){
   animation:fold-out linear both;animation-timeline:--folding;animation-range:exit 0% exit 54%
  }
  @keyframes fold-out{to{scale:.945;opacity:.63}}
 }
}
#body-wrap #post #enhance{scroll-margin-top:85px}
#body-wrap #post .plans .page-track{display:contents}

)atlas"
R"atlas(
/* Player level targets and workshop comparisons share the article typography. */
#body-wrap #post .atlas :is(.study-leaf,.staff-sheet){min-width:0;padding:0;border:0;margin:1.3rem 0;scroll-margin-top:120px}
#body-wrap #post .atlas .study-form{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,138px),1fr));gap:12px;align-items:end}
#body-wrap #post .study-form label{display:flex;flex-direction:column;gap:5px;font-size:14px;line-height:1.5}
#body-wrap #post .study-form :is(input,button){font:inherit;font-variant-numeric:tabular-nums;font-size:16px;color:inherit;
 height:44px;min-width:0;width:100%;border:1px solid var(--rule);border-radius:10px;padding:0 12px;background:var(--efu-card-bg)}
#body-wrap #post .study-form button{color:white;background:var(--accent-ink);border:none;cursor:pointer;font-weight:700}
#body-wrap #post .study-sum{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;column-gap:1rem;
 margin:1rem 0;padding:.3em 0;border-block:1px solid var(--rule);font-variant-numeric:tabular-nums}
#body-wrap #post .study-sum strong{font-size:clamp(1.33rem,3.3vw,2.1rem);letter-spacing:-.02em;color:var(--accent-ink)}
#body-wrap #post .study-fruit img,#body-wrap #post .farm-links img{display:inline-block;box-shadow:none;
 object-fit:contain;vertical-align:middle;margin:0 .42em 0 0;width:44px;height:44px}
#body-wrap #post .study-leaf .forge-values tr.goal>*{background:color-mix(in srgb,var(--accent-ink) 12%,transparent)}
#body-wrap #post .study-leaf .forge-values table{min-width:310px}
#body-wrap #post .staff-sheet legend{font-size:1.13em;line-height:1.6;font-weight:720}
#body-wrap #post .staff-sheet>input{position:absolute;inline-size:1px;block-size:1px;opacity:0}
#body-wrap #post .staff-sheet>label{display:inline-grid;position:relative;min-width:44px;height:44px;cursor:pointer;
 margin:0 5px 0 0;place-items:center;line-height:1.3;color:inherit;font-size:16px;font-weight:670}
#body-wrap #post .staff-sheet>label:after{content:"";width:100%;height:86%;border-radius:45%;position:absolute;inset:auto;
 background:color-mix(in srgb,var(--accent-ink) 14%,transparent);transform:scale(.2);opacity:0}
#body-wrap #post .staff-sheet>input:checked+label{color:var(--accent-ink)}
#body-wrap #post .staff-sheet>input:checked+label:after{transform:scale(1);opacity:1}
#body-wrap #post .staff-sheet>input:focus-visible+label{outline:2px solid var(--accent-ink);outline-offset:2px;border-radius:8px}
#body-wrap #post .staff-list{overflow:auto;max-height:min(605px,63vh);scroll-padding-top:54px;
 scroll-padding-inline-start:154px;overscroll-behavior-inline:contain;isolation:isolate}
#body-wrap #post .staff-list table{display:table;table-layout:auto;width:100%;min-width:max-content;margin:0;
 border-collapse:separate;border-spacing:0}
#body-wrap #post .staff-list tr{display:table-row}
#body-wrap #post .staff-list :is(th,td){display:table-cell;font-variant-numeric:tabular-nums;
 font-size:15px;border:0;border-bottom:1px solid var(--rule);padding:7px 10px;text-align:center;vertical-align:middle;
 white-space:nowrap;color:inherit;line-height:1.5}
#body-wrap #post .staff-list :is(th,td):before{content:none}
#body-wrap #post .staff-list th{position:sticky;z-index:1;background:var(--efu-card-bg)}
#body-wrap #post .staff-list thead th{top:0;z-index:2;height:44px}
#body-wrap #post .staff-list th:first-child{left:0;text-align:start;padding-left:4px}
#body-wrap #post .staff-list thead th:first-child{z-index:3}
#body-wrap #post .staff-list a{display:flex;align-items:center;gap:8px;min-height:42px;white-space:normal;width:142px}
#body-wrap #post .staff-list a img{margin:0;flex:none;border:0;box-shadow:none;width:38px;height:38px;object-fit:contain}
#body-wrap #post .staff-list tr:is(:hover,:focus-within)>*{background:color-mix(in srgb,var(--accent-ink) 10%,var(--efu-card-bg))}
.staff-sheet .staff-range>span{display:none}
#world-1:checked~.staff-list .staff-range>span:nth-child(1),
#world-2:checked~.staff-list .staff-range>span:nth-child(2),
#world-3:checked~.staff-list .staff-range>span:nth-child(3),
#world-4:checked~.staff-list .staff-range>span:nth-child(4){display:inline-block}
@media(max-width:550px){
 #body-wrap #post .atlas .study-form{grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:10px}
 #body-wrap #post .study-sum{flex-direction:column;align-items:flex-start}
 #body-wrap #post .staff-list :is(th,td){font-size:14px;padding:5px 8px}
 #body-wrap #post .staff-list a{gap:5px;width:108px}
 #body-wrap #post .staff-list a img{width:30px;height:30px}
 #body-wrap #post .staff-list{scroll-padding-inline-start:124px}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .staff-sheet>label:after{transition:opacity .22s,transform .36s cubic-bezier(.2,1.5,.32,1)}
 #body-wrap #post .staff-sheet>label:hover:after{transform:scale(.86);opacity:.6}
 #body-wrap #post .study-sum strong,.staff-range>span{animation:exp-appear .36s ease-out both}
 @keyframes exp-appear{from{transform:translateY(.18em);opacity:.2}}
}
)atlas"
R"atlas(

#body-wrap #post :is(.staff-picks,.staff-restore)[hidden]{display:none}
#body-wrap #post .report-data .atlas fieldset.staff-sheet button{display:inline-grid;place-content:center;min-width:38px;min-height:40px;
 cursor:pointer;font:700 19px/1 var(--round);color:var(--accent-ink);border:0;background:transparent;padding:0;border-radius:12px;box-shadow:none;translate:none}
#body-wrap #post .report-data .atlas fieldset.staff-sheet button:focus-visible{outline:2px solid var(--accent-ink);outline-offset:-3px}
#body-wrap #post .report-data .atlas fieldset.staff-sheet button:is(:hover,[aria-pressed=true]){background:var(--tint)}
#body-wrap #post .staff-list .staff-add{vertical-align:middle;float:left;margin-right:3px}
#body-wrap #post .staff-list th:has(.staff-add){padding-left:1px}
#body-wrap #post .staff-list th:has(.staff-add) a{display:inline-flex;vertical-align:middle}
#body-wrap #post .staff-list:has(.staff-add){scroll-padding-inline-start:198px}
#body-wrap #post .staff-picks{position:relative;margin:10px 0;color:var(--efu-fontcolor)}
#body-wrap #post .staff-picks small{display:block;font-size:13px;color:var(--efu-secondtext);line-height:1.6}
#body-wrap #post .staff-picked{display:flex;gap:10px;position:relative;overflow:auto;padding:8px 0;overscroll-behavior-inline:contain}
#body-wrap #post .pinned-pet{flex:0 0 clamp(137px,calc(50% - 5px),186px);position:relative;min-width:0;
 overflow:hidden;border-radius:15px;box-shadow:0 3px 12px #183a4510;background:var(--tint)}
#body-wrap #post .pin-front{display:grid;align-items:center;grid-template-columns:38px minmax(0,1fr) 38px;background:
 linear-gradient(110deg,var(--tint),transparent 67%),var(--efu-card-bg);position:relative;touch-action:pan-y;user-select:none;
 min-height:92px;border-radius:inherit;box-shadow:inset 0 0 0 1px var(--rule);padding-bottom:9px;text-align:center;
 font-size:14px;line-height:1.45;font-variant-numeric:tabular-nums}
#body-wrap #post .pin-front strong{font-size:14px;line-height:1.3;overflow-wrap:anywhere}
#body-wrap #post .pin-front img{grid-area:2/1/4/2;width:37px;height:37px;margin:0;box-shadow:none;object-fit:contain}
#body-wrap #post .pin-front .staff-range{grid-column:2/4;justify-self:center;color:var(--efu-fontcolor)}
#body-wrap #post .pin-front .staff-range:first-of-type{font-weight:750;font-size:18px;color:var(--accent-ink)}
#body-wrap #post .report-data .atlas fieldset.staff-sheet button.pin-grip{touch-action:none;cursor:grab}
#body-wrap #post .report-data .atlas fieldset.staff-sheet button.pin-extra{position:absolute;word-break:keep-all;right:0;top:0;width:62px;height:100%;font-size:14px;line-height:1.5;padding:0 6px;color:var(--efu-white);background:var(--efu-main)}
#body-wrap #post .pinned-pet.peek .pin-front{transform:translateX(-62px)}
#body-wrap #post .pinned-pet.in-hand{z-index:2;overflow:visible;background:transparent}
#body-wrap #post .pinned-pet.in-hand .pin-extra{background:var(--tint)}
#body-wrap #post .pinned-pet.in-hand .pin-front{scale:1.045;box-shadow:0 7px 22px #152e4f27}
#body-wrap #post .staff-stack{display:grid;justify-items:center;gap:7px;position:fixed;inset-inline:0;bottom:calc(82px + env(safe-area-inset-bottom));z-index:33;pointer-events:none}
#body-wrap #post .staff-stack:empty{display:none}
#body-wrap #post .staff-restore{display:flex;align-items:center;gap:16px;pointer-events:auto;
 background:var(--efu-card-bg);font-size:15px;box-shadow:0 6px 32px #061b4140;border-radius:24px;
 width:max-content;max-width:calc(100% - 32px);margin:auto;padding:3px 20px;z-index:33;border:1px solid var(--rule)}
#body-wrap #post .report-data .atlas fieldset.staff-sheet .staff-restore button{font-size:15px;min-width:46px;
 color:var(--accent-ink);font-weight:750;min-height:42px;white-space:nowrap}
#body-wrap #post .staff-stack .staff-restore span{overflow:hidden;white-space:nowrap;text-overflow:ellipsis;min-width:0}
#body-wrap #post .staff-list tbody th:has(.staff-add[aria-pressed=true]){box-shadow:inset 2px 0 var(--accent-ink)}
#world-1:checked~.staff-picks .staff-range>span:nth-child(1),
#world-2:checked~.staff-picks .staff-range>span:nth-child(2),
#world-3:checked~.staff-picks .staff-range>span:nth-child(3),
#world-4:checked~.staff-picks .staff-range>span:nth-child(4){display:inline-block}
@media(max-width:550px){
 #body-wrap #post .staff-list th:has(.staff-add) a{width:88px}
 #body-wrap #post .staff-list:has(.staff-add){scroll-padding-inline-start:137px}
 #body-wrap #post .staff-list :is(th,td){padding-inline:5px}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .pinned-pet:not(.in-hand) .pin-front{transition:translate .29s,scale .29s,transform .29s cubic-bezier(.2,.84,.4,1.18)}
 #body-wrap #post .staff-restore{animation:restore-rise .34s cubic-bezier(.18,.82,.22,1.18)}
 @keyframes restore-rise{from{opacity:0;transform:translateY(80px)}}
}

)atlas"
R"atlas(
/* Initial homestead proficiency. Common score axis, local share per job. */
#body-wrap #post .labor-links{display:flex;align-items:center;flex-wrap:wrap;gap:0 1.2em;margin:.5rem 0}
#body-wrap #post .labor-links a{position:relative;display:inline-flex;align-items:center;min-height:42px;
 color:var(--accent-ink);font:650 15px/1.5 var(--round);text-decoration-color:transparent}
#body-wrap #post .labor-links a:is(:focus-visible,:hover){text-decoration:underline;text-underline-offset:5px}
#body-wrap #post .labor-study .labor-legend{display:flex;flex-wrap:wrap;justify-content:space-between;gap:5px;
 color:var(--efu-secondtext);font-size:14px;margin:12px 0}
#body-wrap #post .labor-study .job-result{--job:var(--accent-ink);margin:0;border-radius:0;border:0;
 padding:0;background:none;border-top:1px solid var(--rule);font-variant-numeric:tabular-nums;scroll-margin-top:120px}
#body-wrap #post .labor-study .job-result:nth-of-type(3n+2){--job:#526fbb}
#body-wrap #post .labor-study .job-result:nth-of-type(3n){--job:#bb7c34}
#body-wrap #post .labor-study .job-result>summary{display:grid;align-items:center;position:relative;
 grid-template-columns:46px minmax(72px,1.15fr) minmax(80px,5fr) minmax(100px,1fr) 25px;
 gap:9px;padding:14px 0;line-height:1.45;border-radius:8px;font-size:16px;color:var(--efu-fontcolor)}
#body-wrap #post .labor-study summary:before{display:none}
#body-wrap #post .labor-study summary:after{content:"＋";display:grid;place-items:center;width:25px;height:30px;
 grid-column:5;color:var(--accent-ink);font:550 18px/1 var(--round);background:none;position:static;transform:none}
#body-wrap #post .labor-study [open]>summary:after{content:"−"}
#body-wrap #post .labor-study summary img{box-shadow:none;border:none;margin:0;width:42px;height:42px;object-fit:contain}
#body-wrap #post .labor-study .job-caption{grid-column:2}
#body-wrap #post .labor-study summary:not(:has(img)) .job-caption{grid-column:1/3}
#body-wrap #post .job-caption small,#body-wrap #post .job-mean small{display:block;color:var(--efu-secondtext);font-size:13px}
#body-wrap #post .job-mean{text-align:right;font-size:22px;line-height:1.3}
#body-wrap #post .job-mean b{color:var(--accent-ink)}
#body-wrap #post .job-points{height:50px;margin-inline:12px;position:relative;display:block;isolation:isolate;
 background:linear-gradient(var(--rule),var(--rule)) center/100% 1px no-repeat}
#body-wrap #post .job-points:before{content:"";position:absolute;inset:10px -15px;
 background:linear-gradient(90deg,transparent,color-mix(in srgb,var(--job) 8%,transparent),transparent);
 transform:perspective(180px) rotateX(39deg);z-index:-1}
#body-wrap #post .job-points i{position:absolute;left:var(--at);top:calc(50% + (var(--rank) - 1)*8px);
 translate:-50% -50%;width:var(--size);height:var(--size);border-radius:50%;
 background:radial-gradient(at 29% 20%,color-mix(in srgb,var(--job) 46%,white),var(--job) 58%,color-mix(in srgb,var(--job) 80%,#26364a));
 box-shadow:inset 0 0 0 .65px #ffffff7d,0 4px 5px color-mix(in srgb,var(--job) 24%,transparent)}
#body-wrap #post .job-points i:only-child{top:50%}
#body-wrap #post .job-result:is([open],:hover,:focus-within)>summary{background:linear-gradient(90deg,transparent,var(--tint),transparent)}
#body-wrap #post .job-detail{padding:0 12px 13px}
#body-wrap #post .job-detail .job-exact{list-style:none;padding:0;margin:.35em 0;display:grid;
 grid-template-columns:repeat(auto-fit,minmax(min(210px,100%),1fr));gap:0 26px}
#body-wrap #post .job-exact li{display:flex;align-items:baseline;gap:.45em;flex-wrap:wrap;position:relative;
 padding:8px 0;margin:0;border-top:1px dashed var(--rule);font-size:15px}
#body-wrap #post .job-exact li:before{content:none}
#body-wrap #post .job-exact li b{margin-right:auto}
#body-wrap #post .job-exact li small{min-width:4.85em;text-align:right;color:var(--accent-ink);font-size:14px;font-weight:700}
@media(max-width:570px){
 #body-wrap #post .labor-study .job-result>summary{grid-template-columns:42px minmax(58px,1fr) auto 20px;
  padding:10px 0 0;gap:5px 8px}
 #body-wrap #post .labor-study summary:after{grid-column:4}
 #body-wrap #post .job-points{grid-row:2;grid-column:1/-1;height:42px}
 #body-wrap #post .job-mean b{font-size:21px}
 #body-wrap #post .job-detail{padding:0 0 10px}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post .job-result:is(:hover,:focus-within,[open]) .job-points i{
   animation:job-float .47s var(--wait) cubic-bezier(.25,.8,.35,1.08) both}
 @keyframes job-float{0%{transform:translateY(0)}50%{transform:translateY(-5px) scale(1.13)}100%{transform:translateY(-1px)}}
}

#body-wrap #post .job-absent{scroll-margin-top:110px;color:var(--accent-ink);font-weight:650}
#body-wrap #post .job-absent:not(:target){display:none}
#body-wrap #post .job-result:target>summary{outline:1px solid color-mix(in srgb,var(--job) 36%,transparent);outline-offset:4px}

)atlas"
R"atlas(
/* The sentence and its source ranks travel together, including across pages. */
#post .atlas .rank-family{display:grid;grid-template-columns:minmax(9rem,26%) minmax(0,1fr);align-items:center;gap:1.2rem;padding:1.12rem 0;border-bottom:1px solid var(--rule);line-height:1.7}
#post .atlas .rank-name{display:flex;gap:.82rem;align-items:center;min-width:0}
#post .atlas .rank-name small{display:block;margin:.16rem 0 0}
#post .atlas .rank-name img{margin:0;width:2.65rem;height:auto;object-fit:contain;filter:drop-shadow(.1rem .25rem .28rem #1336581f)}
#post .atlas .rank-reading{font-size:.95em;text-wrap:pretty}
#post .atlas .rank-scale{display:grid;grid-template-columns:minmax(0,1fr) repeat(3,auto);align-items:center;isolation:isolate}
#post .atlas .rank-scale .atlas-card,#post .atlas .rank-lines .atlas-card{display:flex;gap:0;min-height:44px;justify-content:center;align-items:center;flex-direction:column;padding:.12em .45em;border:0;color:var(--accent-ink);font-variant-numeric:tabular-nums;position:relative;text-align:center}
#post .atlas .rank-scale .atlas-card{min-width:3.45rem;grid-row:1}
#post .atlas .rank-scale .atlas-card~.atlas-card{margin-left:.8rem}
#post .atlas .rank-scale .atlas-card~.atlas-card::before{content:"";height:1px;width:.8rem;background:currentColor;opacity:.32;position:absolute;top:62%;right:100%;z-index:-1}
#post .atlas .rank-scale .atlas-card b{font-size:1.06rem}
#post .atlas .rank-scale small{font-size:.76rem}
#post .atlas .rank-lines .atlas-card{flex-direction:row;text-align:start;justify-content:start;gap:.8em;padding:.6rem 0}
#post .atlas .rank-lines .atlas-card b{font-weight:500;font-size:.94em}
#post .atlas .rank-lines small{white-space:nowrap}
#post .atlas .rank-family .atlas-card:is(:hover,:focus-visible,:target){background:var(--wash);color:var(--efu-main)}
#post .atlas .rank-caption{grid-area:1/1;padding-right:.85em;text-wrap:pretty;visibility:hidden}
#post .atlas .rank-caption:nth-child(2){visibility:visible}
#post .atlas .rank-caption b{color:var(--accent-ink);padding:0 .12em;font-weight:700}
#post .atlas .rank-scale:has(.atlas-card:is(:hover,:focus-visible,:target)) .rank-caption{visibility:hidden}
#post .atlas .rank-scale .atlas-card:focus-visible+.rank-caption,
#post .atlas .rank-scale:not(:has(.atlas-card:focus-visible)) .atlas-card:hover+.rank-caption,
#post .atlas .rank-scale:not(:has(.atlas-card:is(:hover,:focus-visible))) .atlas-card:target+.rank-caption{visibility:visible}
#post .atlas .rank-scale:not(:has(.atlas-card:is(:hover,:focus-visible,:target))) .atlas-card:first-child b{color:var(--accent-ink)}
@media(max-width:1130px){
 #post .atlas .rank-family{grid-template-columns:minmax(0,1fr);gap:.3rem;padding:.85rem 0}
 #post .atlas .rank-name img{width:2.4rem}
 #post .atlas .rank-scale{max-width:100%;grid-template-columns:repeat(3,minmax(0,1fr));row-gap:.4rem}
 #post .atlas .rank-caption{grid-area:1/1/2/-1;padding:0}
 #post .atlas .rank-scale .atlas-card{padding:.18em;grid-row:2;min-width:0}
 #post .atlas .rank-scale .atlas-card b{font-size:clamp(.88rem,4.2vw,1.06rem)}
 #post .atlas .rank-family{gap:.55rem}
}
@media(prefers-reduced-motion:no-preference){
 #post .atlas .rank-name img,#post .atlas .rank-scale b{transition:transform .35s var(--ease)}
 #post .atlas .rank-family:focus-within .rank-name img,#post .atlas .rank-family:hover .rank-name img{transform:translateY(-3px) rotate(-6deg)}
 #post .atlas .rank-scale .atlas-card:is(:hover,:focus-visible) b{transform:translateY(-1px) scale(1.08)}
}
)atlas"
R"atlas(
#body-wrap #post .atlas .egg-reading{margin:1rem 0 2rem}
#post .atlas .egg-footnote{max-width:50em;line-height:1.82;color:var(--muted)}
#body-wrap #post .atlas .egg-members,#body-wrap #post .atlas .egg-qualities{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(18rem,100%),1fr));gap:0 1.8rem;margin:.4rem 0 1.4rem;padding:0;list-style:none}
#body-wrap #post .atlas .egg-members li,#body-wrap #post .atlas .egg-qualities li{list-style:none;display:flex;gap:.8em;align-items:center;margin:0;padding:.6em 0;line-height:1.5;border-bottom:1px solid var(--rule);min-width:0}
#body-wrap #post .atlas :is(.egg-members,.egg-qualities) li::before{content:none}
#body-wrap #post .atlas .egg-members li a:first-child{display:flex;gap:.58em;align-items:center;min-width:0;margin-right:auto;overflow-wrap:anywhere;font-weight:600;color:inherit}
#post .atlas .egg-members img{object-fit:contain;margin:0;min-width:2.7rem;max-width:2.7rem;height:2.7rem;filter:drop-shadow(.05rem .18rem .18rem #1235)}
#post .atlas .egg-members li b{font-variant-numeric:tabular-nums;color:var(--accent-ink)}
#post .atlas .egg-members li a:last-child{white-space:nowrap;display:flex;align-items:center;font-size:.91em;min-height:44px}
#body-wrap #post .atlas .egg-qualities{grid-template-columns:1fr}
#post .atlas .egg-qualities li{justify-content:space-between;flex-wrap:wrap}
#post .atlas .egg-qualities small{display:block;margin:.28rem 0}
@media(prefers-reduced-motion:no-preference){
 #post .atlas .egg-members img{transition:transform .42s var(--ease)}
 #post .atlas .egg-members li:is(:focus-within,:hover) img{transform:translateY(-3px) scale(1.1)}
}
)atlas"
R"atlas(
#body-wrap #post .atlas .egg-facts{display:flex;flex-wrap:wrap;gap:.7rem 2rem;margin:1.2rem 0;padding:.9rem 0 1.1rem;border-block:1px solid var(--rule)}
#post .atlas .egg-facts>div{flex:1 1 6.5rem;min-width:0}
#post .atlas .egg-facts dt{font-size:.83rem;line-height:1.6;color:var(--muted)}
#post .atlas .egg-facts dd{font-size:1.1rem;line-height:1.6;margin:.18rem 0 0;font-weight:600}
#body-wrap #post .atlas .egg-reading h3{display:flex;flex-wrap:wrap;align-items:baseline;gap:.3rem 1rem;margin:1.4rem 0 .45rem}
#post .atlas .egg-reading h3 small{font-size:.88rem;font-weight:500}
#post .atlas .egg-traits .atlas-facts{margin-block:.7em}
#post .atlas .egg-reel{display:none}
@media(prefers-reduced-motion:no-preference){
 #post .atlas .egg-reel:not([hidden]){display:grid;grid-template-columns:minmax(0,1fr) auto;align-items:center;gap:.4em;margin:.7rem 0 1rem;isolation:isolate}
 #post .atlas .egg-reel>div{grid-area:1/1;overflow:hidden;mask-image:linear-gradient(90deg,transparent,#000 4%,#000 96%,transparent)}
 #post .atlas .egg-reel .egg-roll,#post .atlas .egg-roll>div{display:flex;width:max-content;align-items:center}
 #post .atlas .egg-roll>div{min-width:max(56rem,50%);justify-content:space-around}
 #post .atlas .egg-roll span{display:grid;justify-items:center;font-size:.78rem;line-height:1.6;gap:.28rem;padding:.4rem .75rem;min-width:5rem}
 #post .atlas .egg-roll img{width:46px;height:46px;object-fit:contain;margin:0;filter:drop-shadow(.08rem .23rem .18rem #34485933)}
 #post .atlas .egg-roll{animation:egg-visit var(--pace,34s) linear infinite;animation-play-state:paused}
 #post .atlas .egg-reel.mid{--pace:50s}
 #post .atlas .egg-reel.far{--pace:76s}
 #post .atlas .egg-reel label{grid-area:1/2;display:grid;align-content:center;justify-items:center;font-size:.78rem;gap:.25rem;line-height:1.6;cursor:pointer;min-width:4rem;min-height:64px;color:var(--accent-ink)}
 #post .atlas .egg-reel input{position:absolute;clip-path:inset(50%);width:1px;height:1px;margin:0}
 #post .atlas .egg-reel label:focus-within{outline:2px solid currentColor;outline-offset:1px}
 #post .atlas .egg-reel label i{width:1.1rem;height:1.1rem;background:currentColor;clip-path:polygon(16% 0,100% 50%,16% 100%);transition:transform .25s var(--ease)}
 #post .atlas .egg-reel label:hover i{transform:scale(1.12)}
 #post .atlas .egg-reel label strong,#post .atlas .egg-reel input:checked~span{display:none}
 #post .atlas .egg-reel input:checked~strong{display:block}
 #post .atlas .egg-reel input:checked+i{clip-path:polygon(10% 0,38% 0,38% 100%,62% 100%,62% 0,90% 0,90% 100%,10% 100%)}
 html:not(.resting) #post .atlas .egg-reel:has(input:checked):not(.resting) .egg-roll{animation-play-state:running}
 @keyframes egg-visit{to{transform:translateX(-50%)}}
}
@media(max-width:620px){
 #body-wrap #post .atlas .egg-facts{gap:.8rem .7rem}
 #post .atlas .egg-facts>div{flex-basis:44%}
 #body-wrap #post .atlas .egg-qualities li{display:grid;gap:.4em}
 #post .atlas .egg-qualities li>a{min-height:36px;display:flex;align-items:center}
}
)atlas"
R"atlas(
#body-wrap #post .atlas :is(.prize-lookup,.prize-lookup label,.prize-next){display:flex;gap:.65em;align-items:center;flex-wrap:wrap;line-height:1.5}
#body-wrap #post .atlas .prize-lookup{margin-block:.95rem}
#body-wrap #post .atlas .prize-lookup input{border:1px solid var(--rule);border-radius:10px;padding:.5rem .68rem;color:inherit;background:var(--wash);width:7.25em;min-height:44px;font:inherit}
#body-wrap #post .atlas .prize-lookup button{padding:.46rem .9rem;border-radius:2rem;min-height:44px;background:var(--accent-ink);color:var(--efu-card-bg)}
#body-wrap #post .atlas .prize-next{margin-block:.5rem;padding:.9rem 0 1rem;background:linear-gradient(92deg,transparent,var(--wash));border-block:1px solid var(--rule)}
#post .atlas .prize-next b{font-size:1.34em;color:var(--accent-ink)}
#post .atlas .prize-next strong{font-size:1.04em;margin-left:auto}
#body-wrap #post .atlas .prize-map{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,20rem),1fr));column-gap:1.75rem;font-variant-numeric:tabular-nums}
#post .atlas .prize-map>div{display:flex;align-items:center;justify-content:space-between;gap:.75em;padding:.65rem .15rem;margin:0;border-bottom:1px dotted var(--rule);line-height:1.5}
#post .atlas .prize-map dt{font-weight:600;white-space:nowrap}
#post .atlas .prize-map dd{margin:0;text-align:right;font-size:.91em;text-wrap:balance}
#post .atlas .prize-map .next{color:var(--accent-ink);background:var(--wash)}
#body-wrap #post .atlas .badge-jumps{margin-block:1.25rem}
@media(max-width:620px){#body-wrap #post .atlas .prize-next strong{margin:0;flex-basis:100%}}
)atlas"
R"atlas(
/* The reading list shares the article's baseline, colours and motion controls. */
#post .reading-room{container-type:inline-size;font-variant-numeric:tabular-nums;line-height:1.65}
#post .reading-invite{margin:1em 0;display:flex;align-items:center}
#post .reading-invite a{display:inline-flex;align-items:center;gap:.55em;min-height:44px}
#post :is(.reading-room,.reading-elsewhere) :is(ul,ol,li){list-style:none;margin:0;padding:0}
#post :is(.reading-room,.reading-elsewhere) li::before{display:none}
#post :is(.reading-room,.reading-elsewhere) :is(a,summary){overflow-wrap:anywhere;line-height:1.5}
#post :is(.reading-room,.reading-elsewhere) summary{cursor:pointer;color:var(--accent-ink);padding:.7em 0;min-height:44px}
#post .source-heading,#post .source-feature{display:flex;align-items:baseline;justify-content:space-between;flex-wrap:wrap;gap:.4em 1.4em}
#post .source-heading h2,#post .source-feature h3{margin:.22em 0}
#post .source-feature{margin:.4em 0 1em;padding:1em 1.4em;border-inline-start:3px solid var(--accent-ink);background:linear-gradient(110deg,var(--wash),transparent 92%);align-items:center}
#post .source-feature p{margin:.15em 0;line-height:1.5}
#post .source-history,#post .source-heading>span,#post .source-count span,#post .source-kicker time,#post .source-directory :is(small,span){color:var(--efu-secondtext);font-weight:450;font-size:.87em}
#post .source-history b{color:var(--efu-fontcolor)}
#post .source-directory li,#post .reading-elsewhere li{display:grid;grid-template-columns:minmax(0,1fr) auto auto;align-items:center;gap:.5em 1.2em;border-top:1px dashed var(--cut);padding:.6em 0}
#post .source-directory li a{display:grid;align-content:center;min-height:44px}
#post .source-directory small{display:block;line-height:1.65}
#post .source-select{display:flex;align-items:end;gap:.72em;flex-wrap:wrap;margin:1.25em 0}
#post .source-select label{flex:1 1 7em;min-width:0}
#post .source-select label:first-of-type{flex:1.7 1 12em}
#post .source-select span{display:block;color:var(--efu-secondtext);font-size:.88em;line-height:2}
#post .source-select select,#post .source-select button{font:inherit;min-height:44px;padding:.35em .64em;background:var(--efu-card-bg);color:inherit;border:1px solid var(--cut);border-radius:.68em;cursor:pointer;transition:border-color .24s,color .24s,box-shadow .3s}
#post .source-select select{width:100%;text-overflow:ellipsis}
#post .source-select button{padding-inline:1.35em;color:var(--accent-ink);border-color:currentColor}
#post .source-select a{align-self:end;display:inline-flex;align-items:center;min-height:44px}
#post .source-select :is(button,select):is(:focus-visible,:hover){border-color:var(--accent-ink);box-shadow:0 4px 14px var(--wash)}
#post .source-count{padding:.5em 0 1em}
#post .source-count span{display:block}
#post .source-rows>li{position:relative;isolation:isolate;display:grid;grid-template-columns:6.65em minmax(0,1fr) auto;gap:.55em 1.4em;padding:1em .25em;align-items:center;border-top:1px dashed var(--cut)}
#post .source-rows>li::after{content:"";position:absolute;inset:.2em -.45em;background:linear-gradient(105deg,var(--wash),transparent);border-radius:.82em;opacity:0;z-index:-1;pointer-events:none}
#post .source-rows>li:is(:hover,:focus-within)::after{opacity:1}
#post .source-body,#post .source-by,#post .source-more,#post .reading-elsewhere li>div{display:flex;align-items:center;gap:.28em 1em;min-width:0}
#post .source-body>div{min-width:0}
#post .source-body img{flex:none;width:3.1em;height:3.1em;object-fit:contain;margin:0}
#post .source-kicker time{display:block;font-size:.81em}
#post .source-kicker>a,.source-by>a{font-weight:500}
#post .source-body strong{display:block;line-height:1.45;text-wrap:pretty}
#post .source-body strong>a{color:var(--efu-fontcolor);border-bottom:none}
#post .source-body strong>a:is(:hover,:focus-visible){color:var(--accent-ink)}
#post .source-by,#post .source-more,#post .reading-elsewhere li>div{flex-wrap:wrap;font-size:.89em}
#post :is(.source-by,.source-more,.reading-elsewhere) a{display:inline-flex;align-items:center;min-height:34px}
#post .source-rows details{font-size:.94em}
#post .source-rows details[open]{grid-column:2/-1}
#post .source-more{padding:0 0 .7em}
#post .reading-elsewhere{border-block:1px solid var(--rule);margin:1.7em 0}
#post .reading-elsewhere li{grid-template-columns:minmax(5em,.48fr) 1fr}
@container(max-width:590px){
 #post .source-select{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:.48em .6em}
 #post .source-select label:first-of-type{grid-column:1/-1}
 #post .source-select a{justify-content:center}
 #post .source-rows>li{grid-template-columns:minmax(0,1fr);gap:.34em}
 #post .source-rows details[open]{grid-column:auto}
 #post .source-kicker{display:flex;gap:1em;align-items:baseline;font-size:.9em}
 #post .source-kicker time{font-size:.94em}
 #post .source-by{gap:.1em .65em}
 #post .source-directory li{grid-template-columns:minmax(0,1fr) auto;gap:.1em .55em}
 #post .source-directory li>a:first-child{grid-column:1/-1}
 #post .source-feature{padding:.7em .85em}
 #post .source-rows details summary{padding:.45em 0}
}
@media(pointer:coarse){#post :is(.source-by,.source-more,.reading-elsewhere) a{min-height:44px}}
@media(prefers-reduced-motion:no-preference){
 #post .source-rows>li::after{transition:opacity .24s,transform .38s var(--ease);transform:translateX(-.55em)}
 #post .source-rows>li:is(:hover,:focus-within)::after{transform:none}
 #post .source-rows>li:is(:hover,:focus-within) .source-body img{transform:perspective(230px) rotateY(-12deg) translateZ(11px)}
 #post .source-body img{transition:transform .45s var(--ease)}
 #post .reading-room details[open]>:is(ul,.source-more),#post .reading-elsewhere[open] ul{animation:reference-arrive .34s var(--ease) both}
}
)atlas"
R"atlas(
#body-wrap #post .atlas form.source-select{display:flex;align-items:flex-end;gap:.7em;padding:0;margin:1em 0 1.3em;flex-wrap:wrap}
#body-wrap #post .atlas .source-select :is(button,select){min-height:44px;min-width:0;width:100%;border-radius:.68em;font:inherit}
#body-wrap #post .atlas .source-select button{align-self:flex-end;width:auto;padding-inline:1em}
#post .reading-compare>div{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(16em,100%),1fr));gap:1em 1.65em}
#post .reading-compare section{padding:.5em 0;border-top:1px dashed var(--cut)}
#post .reading-compare h4{margin:.3em 0}
#post .reading-compare .reading-original{font-size:.89em}
#post .community-preview .atlas-media>img{width:100%;height:auto;object-fit:contain;max-height:300px}
#post .reading-room .source-rows>li a.source-native{font-weight:650;color:var(--accent-ink)}
#post .source-rows .source-by{line-height:1.4}
#post .source-rows .source-by .reading-original{font-size:.95em;color:var(--efu-secondtext)}
#post .source-rows .source-by .reading-original:hover{color:var(--accent-ink)}
@container(max-width:590px){
 #body-wrap #post .atlas form.source-select{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:.36em .65em;align-items:end}
 #body-wrap #post .atlas form.source-select label:first-of-type{grid-column:1 / -1}
 #body-wrap #post .atlas .source-select button{width:100%}
 #body-wrap #post .atlas form.source-select a{justify-content:center}
 #body-wrap #post .atlas form.source-select button:only-child{grid-column:1 / -1}
 #body-wrap #post .atlas form.source-select button:last-child{grid-column:1 / -1}
 #post .source-kicker>a{min-height:36px;display:inline-flex;align-items:center}
}
)atlas"
R"atlas(

#post .tool-budget{margin-block:1.4em 2.4em;scroll-margin-top:6rem}
#body-wrap #post .atlas form.tool-form{display:block;margin:1rem 0;padding:0;width:100%;border:0;background:none}
#post .tool-form fieldset{min-width:0;margin:1.2em 0;padding:.5em 0 .75em;border:0;border-top:1px solid var(--rule)}
#post .tool-form legend{margin:0;padding-right:1em;color:var(--accent-ink);font-weight:700}
#post .tool-form fieldset>div{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:1rem}
#post .tool-form label{display:grid;grid-template-rows:1fr auto;align-items:end;min-width:0;gap:.35em;font-size:.92em;color:var(--efu-secondtext)}
#body-wrap #post .atlas form.tool-form :is(input,select){position:static;display:block;opacity:1;visibility:visible;width:100%;min-width:0;font-size:16px;font-variant-numeric:tabular-nums;height:2.8em;padding:.4em .6em;background:var(--wash);color:var(--efu-fontcolor);border:1px solid var(--rule);border-radius:.5em}
#post .tool-form label:focus-within{color:var(--accent-ink)}
#post .tool-form>div{display:flex;align-items:center;flex-wrap:wrap;gap:1rem}
#post .budget-result{scroll-margin-top:5rem;margin-block:1em;padding:.4rem 1.2rem;background:linear-gradient(110deg,var(--wash),transparent);border-left:3px solid var(--accent-ink);overflow-wrap:anywhere}
#post .budget-result b{font-variant-numeric:tabular-nums;color:var(--accent-ink)}
@media(max-width:630px){#post .tool-form fieldset>div{grid-template-columns:repeat(2,minmax(0,1fr));gap:.7rem}#post .budget-result{padding:.5rem .7rem}}

)atlas"
R"atlas(
#post .budget-result h3{display:block;line-height:1.6}
#post .budget-result h3 b{display:inline-block;margin-inline:.15em;color:var(--accent-ink);font-size:1.13em}
#post .budget-result p{font-size:.94em}
#post .tool-form input:focus-visible{outline:2px solid var(--accent-ink);outline-offset:1px}
)atlas"
R"atlas(

#post .survey{--map-muted:var(--efu-secondtext);--map-accent:#187669;--map-ground:#203b43;--map-pale:#fffbea;container:survey/inline-size;isolation:isolate}
#post .survey :is(.map-title,.map-title>div,.map-floors,.map-keys,.map-caption,.map-memory){display:flex;flex-wrap:wrap;gap:.35em 1em;align-items:center}
#post .survey .map-title{justify-content:space-between;border-bottom:1px solid var(--rule);margin-block:1.5em .5em;padding-bottom:.45em}
#post .map-title h2{margin:0;border:0;padding:0;letter-spacing:.05em}
#post .map-title>div,#post .survey :is(.map-keys,.map-floors,.map-caption,.map-memory){font-size:.9em;line-height:1.5}
#post .survey :is(.map-title,.map-floors,.map-keys,.map-caption) a{display:inline-flex;align-items:center;gap:.38em;border:0;font-weight:500;padding:.45em 0;line-height:1.4;min-height:36px;color:var(--efu-fontcolor)}
#post .map-floors{padding-block:.15em .45em}
#post .map-floors small,#post .map-keys small{font-size:.78em;opacity:.76}
#post .survey :is(.map-title,.map-floors,.map-keys) a:is([aria-current],:hover){color:var(--accent-ink);box-shadow:inset 0 -2px;font-weight:700}
#post .survey :is(.map-caption,.map-keys){border-block:1px solid var(--rule);padding-block:.28em}
#post .map-keys i{width:.57em;height:.57em;transform:rotate(45deg);border-radius:.12em;background:var(--pin-color,currentColor)}
.map-t1{--pin-color:#176857}.map-t2{--pin-color:#914861}.map-t3{--pin-color:#3966a2}.map-t4{--pin-color:#915b18}.map-t5{--pin-color:#65478b}.map-t6{--pin-color:#226174}.map-t7{--pin-color:#595542}
#post .map-caption{margin:.65em 0 1em}
#post .map-caption span{color:var(--map-muted);margin-right:auto}
#post .survey .map-caption a{color:var(--accent-ink);font-weight:700}
#post .survey .map-filter{font-size:.87em;margin-bottom:0}
#body-wrap #post .atlas form.map-find{display:flex;align-items:end;gap:.65em;flex-wrap:wrap;padding:1em 0;background:none;margin:0;border:0}
#post .map-find label{display:grid;flex:1 1 7em;gap:.32em;min-width:0;color:var(--map-muted);font-size:.8em}
#body-wrap #post .atlas form.map-find :is(select,input){width:100%;min-width:0;max-width:100%;color:var(--efu-fontcolor);background-color:var(--efu-card-bg);padding:.3em .5em;height:2.7em;border:1px solid var(--rule);font-size:16px;border-radius:.5em}
#post .map-find button,#post .survey .map-opt button{cursor:pointer;min-height:42px;min-width:42px;padding:.5em .85em;border-radius:.6em;background:var(--accent-ink);color:var(--efu-card-bg);font:inherit;font-weight:bold;border:0}
#post .map-find a{display:inline-flex;align-items:center;min-height:42px;font-size:.86em;padding-inline:.25em}
#post .map-deck{display:grid;grid-template-columns:minmax(0,1.58fr) minmax(0,1fr);align-items:start;gap:1.25em;position:relative}
#post .map-pane{min-width:0}
#post .map-pane p{font-size:.8em;line-height:1.6;margin:.65em 0;color:var(--map-muted)}
#post .map-window{isolation:isolate;position:relative;aspect-ratio:1/1;overflow:hidden;touch-action:pan-y;user-select:none;border-radius:1em;background:var(--map-ground);outline-offset:3px;box-shadow:inset 0 0 2rem #0001,0 .35rem 1.15rem #182e3915}
#post .map-window[data-ready]{cursor:grab;touch-action:none}
#post .map-window.dragging{cursor:grabbing}
#post .map-scene{isolation:isolate;position:absolute;inset:0;transform-origin:0 0}
#body-wrap #post .map-scene>img{height:auto;aspect-ratio:1/1;max-width:none;max-height:none;position:absolute;inset:auto;object-fit:fill;border-radius:0;margin:0;pointer-events:none;user-select:none;transform:none;transition:none;filter:none;box-shadow:none}
#post .map-scene .map-segment{position:absolute;left:var(--ux);top:var(--uy);height:calc(2.5px * var(--inverse,1));pointer-events:none;transform-origin:0 0;transform:rotate(var(--turn));box-shadow:0 1px 2px #153f47aa;background:repeating-linear-gradient(to right,#ffeda2 0 7px,#fff5c35c 7px 10px)}
#post .map-scene a:is(.map-pin,.map-cloud){display:grid;align-content:center;justify-content:center;gap:0;position:absolute;left:var(--ux);top:var(--uy);transform:translate(-50%,-50%) scale(var(--inverse,1)) scale(var(--lit,1));margin:0;user-select:none;line-height:1;font:700 13px/1.18 system-ui,sans-serif;color:#fff;border:1.7px solid #fffcdf;border-radius:50%;text-align:center;background:var(--pin-color,#185144);box-shadow:0 1px 0 1px #0525365c,0 3px 8px #0a302d66;z-index:1;transition:box-shadow .2s,opacity .2s;width:27px;height:27px;text-decoration:none}
#post .map-scene .map-pin sup{position:absolute;inset:-.2em -.3em auto auto;display:grid;place-items:center;color:var(--map-ground);background:var(--map-pale);border-radius:50%;width:1.35em;height:1.35em;font-size:10px;line-height:1}
#post .map-scene a.map-cloud{--pin-color:#103848e8;width:45px;height:45px;box-shadow:0 0 0 .26em #f5ffff33,0 2px 7px #17343570,inset 0 0 0 2px #1b5359}
#post .map-scene .map-cloud b{font-size:15px;line-height:1.15;color:#fff}
#post .map-scene .map-cloud small{font-size:10px;line-height:1.2;color:#f3daa0;letter-spacing:.07em}
#post .map-scene a:is(.map-pin,.map-cloud):is(:hover,:focus-visible,:target,.is-lit){--lit:1.23;z-index:5;box-shadow:0 0 0 3px #ddac56,0 0 0 6px #fff4,0 .1rem .5rem #0029;opacity:1;outline:0;filter:none}
#post .map-opt:not([hidden]){display:flex;align-items:center;flex-wrap:wrap;gap:.42em;margin-top:.7em}
#post .survey .map-opt button{font-size:.84em;background:var(--wash);color:var(--accent-ink);border:1px solid var(--rule)}
#post .survey .map-opt button:last-child{margin-left:auto}
#post .survey .map-opt button:is(:hover,:focus-visible){background:var(--accent-ink);color:var(--efu-card-bg)}
#post .survey .map-opt button[disabled]{opacity:.53;cursor:default}

)atlas"
R"atlas(

#post .map-log{min-width:0;display:flex;flex-direction:column;counter-reset:seen}
#post .survey .map-memory{order:-1;font-size:.73em;gap:.55em;padding:0 .2em .65em;align-items:center;border-bottom:1px solid var(--rule)}
#post .map-memory span{margin-right:auto;font-weight:600;white-space:nowrap}
#post .map-memory b:before{content:counter(seen)}
#post .map-stop input:checked{counter-increment:seen}
#post .map-log label:not([hidden]){cursor:pointer;display:flex;gap:.32em;line-height:1.55;align-items:center;min-height:2.45em}
#body-wrap #post .atlas .map-log input[type=checkbox]{width:18px;height:18px;position:static;inset:auto;opacity:1;visibility:visible;appearance:auto;flex:none;accent-color:var(--accent-ink);cursor:pointer;margin:0}
#post .map-list{list-style:none;overflow:auto;margin:0;padding:0 .45em .4em 0;max-height:min(64cqw,48em);font-size:.87em;line-height:1.6;overscroll-behavior:contain;scrollbar-width:thin;scroll-padding-top:1em;overflow-anchor:none}
#post .map-list li{list-style:none;position:relative;padding:.75rem .45rem;border-bottom:1px dashed var(--rule);margin:0;scroll-margin-top:2em}
#post .map-list li:before{display:none}
#post .map-list li:is(:target,.is-lit,:focus-within){background:linear-gradient(to right,var(--wash),transparent);box-shadow:inset 2px 0 var(--accent-ink)}
#post .map-list li:has(input[data-ink]:checked):not(:has(input[data-ink]:not(:checked))) .map-object{text-decoration:line-through;color:var(--map-muted)}
#post .map-pin.is-faded{opacity:.35}
#post .map-log:has([data-fade]:checked) li:not(:has([data-ink]:not(:checked))){height:0;padding-block:0;overflow:hidden;border:0;visibility:hidden}
#post .map-deck:has([data-fade]:checked) .map-pin.is-faded{visibility:hidden}
#post .map-list li>a,#post .map-legend{display:flex;align-items:center;gap:.6em;line-height:1.5;min-height:2.35em}
#post .map-list li>a b,#post .map-legend a.map-id{display:grid;place-content:center;flex:none;border-radius:50%;background:var(--wash);color:var(--accent-ink);min-width:2.2em;height:2.2em;line-height:1;font-weight:700}
#post .map-list li>a i{margin-left:auto;font-style:normal}
#post .map-list li>a small{color:var(--map-muted);padding-left:.4em}
#post .map-legend img{width:2.6em;height:2.6em;margin:0;object-fit:contain;box-shadow:none;border-radius:.35em}
#post .map-legend .map-object{font-weight:700;font-size:1.04em;color:var(--efu-fontcolor)}
#post .map-state{margin:.25em 0;color:var(--map-muted)}
#post .map-list details{padding:0;border:0;background:none;margin:.25em 0;border-radius:0}
#post .map-list summary{font-weight:550;cursor:pointer;font-size:.95em;min-height:2.35em;line-height:1.5;color:var(--accent-ink)}
#post .map-list p{font-size:.92em;margin:.45em 0}
#post .map-list dl{margin:0;display:grid;grid-template-columns:minmax(0,.8fr) minmax(0,1.6fr);gap:.3em .65em;padding:.6em 0}
#post .map-list dt{color:var(--map-muted);font-weight:500}
#post .map-list dd{margin:0}
#post .map-list dd dl{display:block}
#post .map-list dd dl dt{display:none}
#post .map-list dd dl dd{margin-bottom:.4em}
#post .map-list .map-photo img{width:100%;height:auto;margin:0}
#post .map-list .map-origin{margin:.12em 0;text-align:right;font-size:.88em}
#post .map-origin a{display:inline-block;min-height:2.25em;padding:.25em .5em;border-bottom:1px solid var(--rule)}
#post .map-origin a[aria-current]{color:var(--map-muted)}
#post .map-deck:fullscreen{display:grid;background:var(--efu-card-bg);padding:1.2em;margin:0;width:100vw;height:100dvh;overflow-y:auto;justify-content:center;grid-template-columns:minmax(0,min(77dvh,67vw)) minmax(15em,26rem);align-content:center}
#post .map-deck:fullscreen .map-list{max-height:76dvh}
@container survey (max-width:655px){
 #post .map-deck{grid-template-columns:minmax(0,1fr);gap:.4em}
 #post .map-list{max-height:58dvh;padding-right:0}
 #post .map-list li{scroll-margin-top:.25em}
 #post .survey :is(.map-floors,.map-keys){gap:.12em .89em}
 #post .survey .map-caption{gap:.35em .75em}
 #post .map-find label{flex:1 1 40%}
 #post .survey .map-floors a{min-height:2.25em;padding-block:.32em}
 #post .map-title h2{font-size:1.28em}
 #post .map-scene a.map-cloud{width:39px;height:39px}
 #post .map-scene .map-cloud b{font-size:13px}
 #post .map-list dl{grid-template-columns:minmax(0,.7fr) minmax(0,1.8fr)}
 #post .survey .map-memory{font-size:.82em}
}
@media(max-width:710px){#post .map-deck:fullscreen{grid-template-columns:minmax(0,1fr);padding:.7em;align-content:start}}
@media(prefers-reduced-motion:no-preference){
 #post .map-scene .map-segment{background-size:20px 100%;animation:walk-line 2s linear infinite}
 #post .map-deck:not(.map-awake) .map-segment{animation-play-state:paused}
 #post .map-cloud small,#post .map-legend img{transition:transform .22s}
 #post .map-cloud:hover small{transform:translateY(-.12em)}
 #post .map-list li.is-lit .map-legend img{transform:translateY(-3px) scale(1.09)}
}
@keyframes walk-line{to{background-position-x:20px}}

)atlas"
R"atlas(

#body-wrap #post .atlas .survey .map-scene a:is(.map-pin,.map-cloud),#body-wrap #post .atlas .survey .map-scene a.map-cloud b{color:#fff!important;text-shadow:0 1px 1px #102c36}
#body-wrap #post .atlas .survey .map-scene a.map-cloud small{color:#fff2b9!important}
#post .map-dense .map-scene:before{content:"";position:absolute;z-index:1;pointer-events:none;inset:0;background:linear-gradient(to right,#fff9 1px,#13334554 1px 2px,transparent 2px),linear-gradient(to bottom,#fff9 1px,#13334554 1px 2px,transparent 2px);background-size:25% 25%}
#post .map-scene .map-pointer{position:absolute;left:var(--ux);top:var(--uy);height:calc(1.5px * var(--inverse,1));pointer-events:none;transform-origin:left center;transform:rotate(var(--turn));background:#fffbec;box-shadow:0 0 2px #172e38}
#post .map-scene .map-pointer:before{content:"";position:absolute;top:50%;left:0;transform:translate(-50%,-50%) scale(var(--inverse,1));width:6px;height:6px;background:white;border:1px solid #163940;border-radius:50%}
#post .map-pool{margin:1em 0;scroll-margin:6rem}
#post .map-pool dl{font-size:.9em;display:grid;grid-template-columns:minmax(0,1fr) minmax(0,2fr);align-items:center;margin:.5em 0;line-height:1.75}
#post .map-pool :is(dt,dd){margin:0;padding:.35em .1em;border-bottom:1px solid var(--rule)}
#post .map-list :is(a,summary,input){scroll-margin-top:3em}
#body-wrap #post .atlas .map-scene a.map-pin{font-weight:700}
#post .survey .map-log .map-memory{gap:.4em .75em}
#post .map-title>div a:first-child:before{content:"";width:1.15em;height:1px;background:var(--accent-ink);margin-right:.1em}

)atlas"
R"atlas(
#post :is(#estimate,#incubator){scroll-margin-top:6rem}
#body-wrap #post .atlas .hatch-stock{margin:.5em 0 1.25em;padding:.8em 0;border-block:1px solid var(--rule)}
#post .hatch-stock>div{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,266px),1fr));gap:.45em 1.3em;max-height:min(56vh,33em);overflow-y:auto;scroll-padding:1rem;padding:.5em}
#body-wrap #post .tool-form .hatch-stock label{display:grid;grid-template-columns:38px minmax(0,1fr) 5.5em;grid-template-rows:auto;align-items:center;gap:.45em;padding:.45em 0;border-bottom:1px dotted var(--rule)}
#post .hatch-stock label span{grid-column:2}
#post .hatch-stock small{display:block;font-size:.8em;opacity:.86}
#post .hatch-stock summary,#post .hatch-row summary{cursor:pointer;color:var(--accent-ink);font-weight:600}
#body-wrap #post .atlas :is(.hatch-results,.hatch-possibilities,.hatch-mix ul){list-style:none;padding:0;margin:.4em 0}
#post .hatch-results{display:grid;gap:1em}
#post .hatch-row{border-top:1px solid var(--rule);padding:.8em 0}
#post .hatch-row header,#post .hatch-mix li{display:flex;align-items:center;justify-content:space-between;gap:.5em;flex-wrap:wrap}
#post .hatch-row b,#post .hatch-possibilities b{font-size:1.26em;color:var(--accent-ink);font-variant-numeric:tabular-nums}
#post .hatch-row>dl{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:.5em;margin:.6em 0;padding:.5em 0 .65em;background:linear-gradient(100deg,transparent,var(--wash),transparent)}
#post .hatch-row dt{color:var(--efu-secondtext);font-size:.88em}
#post .hatch-row dd{margin:0;font-weight:bold;font-variant-numeric:tabular-nums}
#post .hatch-row>details{font-size:.95em}
#post #incubator :is(h3,li,header) a:has(img){display:inline-flex;gap:.5em;align-items:center;vertical-align:middle}
#post .hatch-mix ul{display:grid;gap:.55em 2em;grid-template-columns:repeat(auto-fit,minmax(min(100%,245px),1fr))}
#post .hatch-mix li{padding:.45em 0;border-bottom:1px dotted var(--rule)}
#post #incubator :is(.hatch-row,.hatch-stock label,.hatch-mix li) img{display:block;margin:0;object-fit:contain;flex-shrink:0;filter:drop-shadow(0 4px 4px #21345018)}
#post .hatch-mix{padding-block:1em}
@media(max-width:930px){#post .hatch-form fieldset:first-of-type>div{grid-template-columns:repeat(2,minmax(0,1fr))}}
@media(max-width:530px){#post .hatch-form fieldset:first-of-type>div{grid-template-columns:1fr}
#post .tool-form.hatch-form fieldset:first-of-type label{grid-template-columns:minmax(4.8rem,auto) minmax(0,1fr);grid-template-rows:auto;align-items:center}
#post .hatch-row>dl{grid-template-columns:1fr;gap:.2em}
#post .hatch-row>dl>div{display:flex;justify-content:space-between;align-items:baseline;gap:.5em;flex-wrap:wrap}}
)atlas"
R"atlas(
#body-wrap #post .atlas .plans .party form.draft-copy{display:inline-flex;align-items:center;min-width:0;width:auto;padding:0;margin:0;border:0;background:none}
#post .tool-nav{margin:0 0 1.6em;gap:.4em 1em}
#body-wrap #post .atlas .tool-nav [aria-current=page]{color:var(--accent-ink);text-decoration:underline;text-underline-offset:.35em;text-decoration-thickness:2px}
#post :is(#squad,#duel,#matches,#roster,#picker){scroll-margin-top:6rem}
#body-wrap #post .tool-form.draft-edit fieldset>div{grid-template-columns:repeat(auto-fit,minmax(min(100%,190px),1fr));align-items:end}
#post .draft-edit .draft-btn,#post .draft-foe{display:flex;gap:.6em 1em;align-items:center;margin:.95em 0;flex-wrap:wrap}
#post .draft-foe>label{flex:1 1 10em}
#body-wrap #post .atlas .draft-edit summary{font-weight:650;color:var(--accent-ink);cursor:pointer}
#body-wrap #post .atlas .draft-edit select option{background:var(--efu-card-bg);color:var(--efu-fontcolor)}
#post .draft-party{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));margin:1.2em 0;gap:1.5em 0;align-items:stretch}
#post .draft-party.arena-party{grid-template-columns:repeat(4,minmax(0,1fr))}
#body-wrap #post .draft-party section{padding:0 .75em 1em;margin:0;min-width:0;background:linear-gradient(180deg,var(--wash),transparent 80%);border-left:1px dashed var(--rule)}
#body-wrap #post .draft-party h4{display:flex;align-items:center;justify-content:center;margin:0;padding:.55em 0;font-size:.94em;text-align:center;font-weight:660;letter-spacing:.06em;color:var(--accent-ink);border-top:1px solid var(--rule)}
#body-wrap #post .draft-party section>div{display:flex;flex-direction:column;align-items:center;text-align:center;gap:.3em;line-height:1.44;min-height:6.7em;padding:.6em 0;font-size:.92em}
#body-wrap #post .draft-party section>div:not(:first-of-type){border-top:1px dotted var(--rule)}
#body-wrap #post .draft-party section>div .teammate{flex-direction:column;font-size:1.09em}
#body-wrap #post .draft-party section>div .teammate img{width:clamp(56px,6.5vw,84px);height:auto;aspect-ratio:1}
#body-wrap #post .draft-party section>div:nth-of-type(3) .teammate img{width:48px}
#body-wrap #post .draft-party .atlas-links{gap:.4em .8em;margin:.4em 0;justify-content:center;font-size:.9em}
#post .draft-party :is(small,span),#post .draft-set small{overflow-wrap:anywhere}
#post .draft-set small,#post .draft-party small{display:block;color:var(--efu-secondtext);font-size:.94em}
#post .draft-total b{font-size:1.36em;color:var(--accent-ink)}
#post .draft-notes{color:var(--accent-ink)}
#post .draft-matrix>div{max-width:100%;overflow-x:auto;overscroll-behavior-x:contain;background:var(--efu-card-bg)}
#body-wrap #post .atlas .draft-matrix table{display:table;min-width:100%;width:max-content;margin:0;border-spacing:0;white-space:nowrap;color:var(--efu-fontcolor)}
#body-wrap #post .atlas .draft-matrix :is(th,td){text-align:center;padding:.58em;border:none;border-bottom:1px solid var(--rule);font-size:.86rem;font-variant-numeric:tabular-nums}
#body-wrap #post .atlas .draft-matrix th{background:var(--efu-card-bg);color:var(--efu-fontcolor)}
#post .draft-matrix :is(th,td):first-child{position:sticky;left:0;z-index:1}
#post .draft-matrix .in-line th{text-decoration:underline;text-decoration-thickness:2px;text-underline-offset:.3em;text-decoration-color:var(--accent-ink)}
#post .draft-matrix :is(td.marked,tr:hover td){background:var(--wash)}
#post .draft-matrix .adv{color:var(--accent-ink);font-weight:750}
#post .draft-matrix .weak{color:light-dark(#a1503f,#ffa68d)}
#body-wrap #post .draft-set li{display:grid;align-items:center;grid-template-columns:minmax(0,1fr) minmax(0,1.6fr) auto;padding:.6em 0;gap:.3em 1em;border-bottom:1px dotted var(--rule)}
#body-wrap #post .draft-set ul{padding:0;list-style:none}
#body-wrap #post .draft-set li>a:last-child,#body-wrap #post .draft-ideas a{display:inline-flex;align-items:center;min-height:44px;gap:.25em;color:var(--accent-ink)}
#body-wrap #post .draft-ideas img{margin:0;object-fit:contain;filter:drop-shadow(0 .2em .2em #142f4425)}
@media(max-width:800px){#post .draft-party.arena-party{grid-template-columns:repeat(2,minmax(0,1fr))}#body-wrap #post .draft-set li{grid-template-columns:minmax(0,1fr) auto}#post .draft-set li>a:last-child{grid-column:2;grid-row:1/3}#post .draft-set li>div{grid-column:1}}
@media(max-width:566px){
#body-wrap #post .tool-form.draft-edit fieldset>div{grid-template-columns:1fr;gap:.55rem}
#post .draft-edit label{display:grid;grid-template-columns:minmax(4rem,auto) minmax(0,1fr);grid-template-rows:auto;align-items:center}
#post .draft-party:not(.arena-party){grid-template-columns:1fr}
#body-wrap #post .draft-party:not(.arena-party) section>div{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1.1fr);align-items:center;text-align:left;gap:.2em .6em;min-height:3.4em}
#body-wrap #post .draft-party:not(.arena-party) section>div .teammate{grid-row:1/3;justify-content:center;font-size:1.02em}
#body-wrap #post .draft-party:not(.arena-party) section>div:nth-of-type(3) .teammate{grid-column:1/3;flex-direction:row}
#body-wrap #post .draft-party.arena-party section{padding-inline:.45em}
#body-wrap #post .hatch-mix .atlas-facts>div{grid-template-columns:minmax(8em,1fr) auto}
}
)atlas"
R"atlas(
/* Reading desk and screenings share the page's ink and paper. */
#body-wrap .source-credit,#post .atlas .source-credit,#footer .source-credit {
 display:inline; color:var(--efu-secondtext); font-size:.8rem; font-weight:450; line-height:1.55;
 letter-spacing:.015em; overflow-wrap:anywhere; text-decoration:none; cursor:text
}
#post .source-directory li { grid-template-columns:minmax(0,1fr) auto }
#post .source-by,#post .reading-elsewhere li>div,#post .source-jump { gap:.34rem .85rem;flex-wrap:wrap }
#post .source-credit+.source-credit,#post .source-jump>.source-credit { margin-inline-start:.45em }
#body-wrap .local-edition { display:none;scroll-margin-top:6rem;min-width:0 }
#body-wrap .local-edition:target {
 display:block; padding:clamp(14px,3vw,32px);margin:1.25em 0 2.25em;
 border:1px solid var(--rule);border-radius:1.1em;background:var(--efu-card-bg);overflow-wrap:anywhere
}
#body-wrap .local-edition:focus {outline:0}
#body-wrap .local-edition header { font-size:.88rem;color:var(--efu-secondtext) }
#body-wrap .local-edition header span { color:var(--accent-ink) }
#body-wrap .local-edition h3 { font-size:clamp(1.1rem,2.4vw,1.45rem);line-height:1.45;margin:.55em 0 }
#body-wrap .local-edition>img { display:block;max-width:100%;width:auto;height:auto;max-height:min(46vh,25rem);object-fit:contain;margin:1em auto;border-radius:.8em }
#body-wrap .local-edition:has(>.clip-player[open])>img { display:none }
#body-wrap .local-edition>nav { display:flex;flex-wrap:wrap;gap:.2em 1.25em;align-items:center;margin-top:1em;border-top:1px dashed var(--rule);padding-top:.5em }
#body-wrap :is(.local-edition>nav a,.play-site) { display:inline-flex;align-items:center;min-height:44px;color:var(--accent-ink);font-weight:550;line-height:1.5 }
#body-wrap .local-edition>nav>a:last-child { margin-inline-start:auto }
#body-wrap .local-edition>.play-site { margin-inline-start:1em }
#body-wrap .clip-player { display:block;min-width:0;width:100%;flex:1 1 100%;margin:.9rem 0;overflow:visible;padding:0;text-align:start }
#body-wrap .clip-player>summary { display:inline-flex;position:relative;gap:.6em;align-items:center;padding:.54em 1.05em;min-height:44px;cursor:pointer;
 background:var(--tint);color:var(--accent-ink);font-size:.98rem;font-weight:590;border-radius:2em;line-height:1.55;list-style:none;max-width:100% }
#body-wrap .clip-player>summary::-webkit-details-marker {display:none}
#body-wrap .clip-player>summary::after { content:'＋';font-weight:500;transform:none;transition:transform .24s }
#body-wrap .clip-player[open]>summary::after { transform:rotate(45deg) }
#body-wrap .clip-frame:not(:empty) { display:block;aspect-ratio:16/9;width:100%;min-width:200px;min-height:200px;background:#121823;margin-top:1rem;border-radius:12px;overflow:hidden }
#body-wrap .clip-frame iframe {display:block;width:100%;height:100%;min-height:200px;aspect-ratio:16/9;margin:0;border:0}
#body-wrap .clip-backup { display:flex;align-items:center;flex-wrap:wrap;gap:.35em 1em;color:var(--efu-secondtext);font-size:.88rem }
#body-wrap .clip-player.film-ready summary {color:light-dark(#156e60,#8ce1cf);background:light-dark(#e6f6f0,#223d39)}
@media(prefers-reduced-motion:no-preference) {
 #body-wrap .clip-player[open]:not(.film-ready) summary { background:linear-gradient(108deg,transparent 35%,#75b4eb43 47%,transparent 60%) 105% center/250% 100%,var(--tint);animation:screen-wait 1.25s ease 6 }
 @keyframes screen-wait { to {background-position:-5% center} }
 #body-wrap .clip-player.film-ready summary {animation:screen-ready .5s ease both}
 @keyframes screen-ready { 35% {box-shadow:0 0 0 5px #71cfbd43} 100%{box-shadow:0 0 0 9px #71cfbd00} }
 #body-wrap .local-edition:target {animation:reference-arrive .34s var(--ease) both}
}
@media(max-width:520px) { #body-wrap .local-edition:target{padding:.75em} #body-wrap .clip-player>summary{font-size:.9rem} }
)atlas"
R"atlas(
#body-wrap #post .clip-player>summary,#body-wrap #post .atlas .clip-player>summary {
 display:inline-flex; padding:.5em 1.1em; gap:.65em; cursor:pointer; border:none; align-items:center; text-decoration:none; justify-content:start
}
#body-wrap #post .clip-player>summary:before { display:none }
#body-wrap #post .clip-player>summary::after,#body-wrap #post .atlas .clip-player>summary::after {
 display:inline;content:'+';border:0;rotate:none;margin:0;width:auto;height:auto;line-height:1;font-size:1.25em;text-decoration:none
}
#body-wrap #post .clip-player[open]>summary::after { transform:rotate(45deg) }
#body-wrap .local-edition .news-desk { margin:1.3em 0 .9em;line-height:1.92;max-width:56em }
#body-wrap .local-edition .news-desk>b { color:var(--accent-ink);font-size:.9rem }
#body-wrap .local-edition .news-desk p { margin:.46em 0 }
#body-wrap .press-record { display:grid;grid-template-columns:minmax(6em,auto) 1fr;gap:.4em 1.2em;line-height:1.8;font-size:.92rem;margin-block:1em }
#body-wrap .press-record dt {color:var(--accent-ink);font-weight:600}
#body-wrap .press-record dd {margin:0;overflow-wrap:anywhere}
#body-wrap .press-record span {display:block;font-variant-numeric:tabular-nums}
@media(max-width:520px) { #body-wrap .press-record{grid-template-columns:1fr} }
)atlas"
R"atlas(
#post .atlas .fee-check { display:flex;flex-wrap:wrap;gap:.1em 1.2em;align-items:center;border-block:1px dashed var(--rule);padding:.45em 0;margin:.8em 0 }
#post .fee-check span,#post .fee-note {color:var(--efu-secondtext);font-size:.86rem}
#post .fee-check .atlas-links {margin:0}
#post .fee-check .atlas-links a[aria-current] { color:var(--accent-ink);box-shadow:inset 0 -2px currentColor }
#post .atlas .ride-pair {display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,320px),1fr));gap:.9em}
#post .ride-pair>section {min-width:0;border-block:1px solid var(--rule);padding:.1em 1em 1em;background:linear-gradient(151deg,var(--tint),transparent 72%)}
#post .ride-pair h4 {display:flex;align-items:center;gap:.7em;margin:.6em 0}
#post .ride-pair h4 small {font-weight:600}
#post .ride-conditions {display:flex;gap:.4em 1.2em;flex-wrap:wrap;font-variant-numeric:tabular-nums;color:var(--accent-ink)}
#post .ride-pair dd {font-variant-numeric:tabular-nums}
#post .ride-pair b,#post .ride-list b {color:var(--accent-ink);font-size:1.13em;margin-inline-end:.25em}
#post .ride-pair p,#post .ride-pair small,#post .ride-list small {color:var(--efu-secondtext);font-size:.92rem}
#post .ride-pair .atlas-facts>div {grid-template-columns:minmax(5em,37%) minmax(0,1fr)}
#post .ride-form fieldset>div {display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,15rem),1fr));gap:.8rem 1.25rem}
#post .ride-form label,#post .ride-form fieldset {min-width:0}
#post .ride-form fieldset {border:0;border-top:1px dashed var(--rule);padding:.8em 0}
#post .ride-form legend {color:var(--accent-ink);font-weight:650;padding-right:.75em}
#post .ride-form select,#post .ride-form input {width:100%;min-width:0;max-width:100%}
#body-wrap #post .atlas .ride-list {display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,390px),1fr));gap:0 1.8em;list-style:none;padding:0;margin:0}
#body-wrap #post .atlas .ride-list li {display:grid;grid-template-columns:minmax(7em,1fr) minmax(7.6em,auto) auto;
 min-width:0;align-items:center;gap:.37em .68em;border-top:1px dashed var(--rule);padding:.78em 0;margin:0;line-height:1.5;font-variant-numeric:tabular-nums}
#body-wrap #post .atlas .ride-list li:before {display:none}
#post .ride-list li>div {min-width:0;overflow-wrap:anywhere}
#post .ride-list li>div:nth-child(2)>small:last-child {display:block;font-size:.83rem}
#post .ride-list nav {display:flex;flex-wrap:wrap;gap:.25em;align-items:center}
#post .ride-list nav a {min-width:44px;min-height:44px;display:grid;place-items:center;color:var(--accent-ink);border-radius:.8em;font-size:.86rem}
#post .ride-list nav a:is(:hover,:focus-visible,[aria-current]) {background:var(--tint)}
#post .ride-list li:has([aria-current]) {background:linear-gradient(120deg,var(--tint),transparent 70%)}
#post .ride-list .teammate,#post .ride-pair .teammate {display:flex;align-items:center;gap:.55rem;min-width:0}
#post .ride-list .teammate img,#post .ride-pair .teammate img {width:46px;height:46px;object-fit:contain}
@media(max-width:516px) {
 #body-wrap #post .atlas .ride-list li {grid-template-columns:minmax(5.5em,1fr) minmax(5em,auto) auto;gap:.45em}
 #post .ride-list nav {flex-direction:column;gap:0}
 #post .ride-list .teammate {align-items:start;flex-direction:column;gap:0}
 #post .ride-list small {font-size:.81rem}
}
@media(max-width:364px){ #post .ride-pair>section{padding:.1em .2em 1em} }
@media(prefers-reduced-motion:no-preference){
 #post .ride-pair>section{animation:reference-arrive .35s var(--ease) both}
 #post .ride-list li .teammate img{transition:transform .34s var(--ease)}
 #post .ride-list li:is(:hover,:focus-within) .teammate img{transform:perspective(130px) translate3d(2px,-3px,8px) rotate(-4deg)}
}
)atlas"
R"atlas(
#post .market-desk {font-variant-numeric:tabular-nums;container:market/inline-size}
#post .market-desk :is(section,form){scroll-margin-top:5.2rem}
#post .market-desk :is(h3,h4){overflow-wrap:anywhere}
#post .market-desk #prices,#post .market-desk #ledger {padding-top:.4rem}
#post .market-desk .tool-form fieldset>div {grid-template-columns:repeat(4,minmax(0,1fr));gap:.6rem 1rem}
#post .market-desk .tool-form label span {line-height:1.5}
#post .market-desk .tool-form :is(select,input) {max-width:100%}
#post #warehouse fieldset>div {grid-template-columns:repeat(2,minmax(0,1fr))}
#post #warehouse .draft-btn {display:flex;align-items:center;flex-wrap:wrap;gap:.7em}
#post .sale-bag li .sale-routes {grid-column:1/-1;display:flex;align-items:center;flex-wrap:wrap;gap:.35em 1.2em;color:var(--accent-ink);font-size:.86em;padding-left:.12em}
#post .sale-bag li .sale-routes a {display:inline-flex;align-items:center;min-height:2.1em;gap:.28em;color:inherit;font-weight:550}
#post .sale-cover div:first-of-type>span {display:block}
#post #counter .sale-limit a {display:inline-block;margin:.15em .5em;white-space:normal;color:var(--accent-ink)}
#post #counter .sale-formula {text-wrap:pretty}
#post #warehouse fieldset>div>label:first-child {grid-column:auto}
#post #counter .sale-cover {margin-top:.8em}
#body-wrap #post .atlas .market-desk :is(ol,ul) {list-style:none;padding:0;margin:.6em 0 1.3em}
#body-wrap #post .atlas .market-desk li {padding:0;margin:0;border-top:1px dashed var(--rule);line-height:1.55;min-width:0}
#body-wrap #post .atlas .market-desk li:before {display:none}
#post .market-desk .sale-list li>a,#post .sale-events li>a {background:none;border:0;display:grid;align-items:center;gap:.35em 1em;
 grid-template-columns:3.25em minmax(0,2.6fr) minmax(0,1.2fr) minmax(0,1.06fr) minmax(0,1.14fr);
 color:inherit;padding:.81em .6em;text-decoration:none;border-radius:.8em;transition:background-color .25s}
#post .market-desk .sale-list li>a:is(:focus-visible,:hover,[aria-current]),#post .sale-events li>a:is(:focus-visible,:hover,[aria-current]) {background-color:var(--wash)}
#post .sale-list a>span {min-width:0;overflow-wrap:anywhere;text-align:right}
#post .sale-list a>span:first-of-type {grid-column:2;text-align:left}
#post .sale-list a>span.sale-figure {grid-column:3 / -1;color:var(--accent-ink);font-size:.85em}
#post .market-desk small,#post .market-desk dt,#post .sale-cover>div>span {font-size:.83em;line-height:1.5;color:var(--muted);overflow-wrap:anywhere}
#post .market-desk .sale-list small {display:block}
#post .market-desk .sale-list strong,#post .sale-bag li>span b {font-size:1.1em;color:var(--accent-ink)}
#post .market-desk :is(.sale-list,.sale-bag,.sale-cover) img {width:auto;max-width:100%;object-fit:contain;margin:0;box-shadow:none;filter:drop-shadow(0 5px 3px #334f7622)}
#post .sale-cover {display:grid;align-items:center;grid-template-columns:5.8em 1fr auto;gap:1em;margin:1em 0 0;
 border-block:1px solid var(--rule);padding:1.12em .8em;background:linear-gradient(106deg,transparent,var(--wash) 30%,transparent);overflow-wrap:anywhere}
#post .sale-cover div:first-of-type {grid-column:2}
#post .sale-cover h3 {padding:0;margin:.28em 0;line-height:1.45}
#post .sale-cover h3:before {display:none}
#post .sale-cover>div:last-child {text-align:right}
#post .sale-cover strong {display:block;font-size:1.75em;line-height:1.35;color:var(--accent-ink)}
#post .market-desk .sale-formula {margin:.6em 0}
#post .market-desk .sale-compare {display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:.8em;margin:1.3em 0 .5em}
#post .sale-compare dd {margin:0;font-size:1.14em;font-weight:650;color:var(--accent-ink);overflow-wrap:anywhere}
#post .sale-events li>a {grid-template-columns:1fr auto}
#post .sale-events li small {display:inline-block;margin-left:.5em}
#body-wrap #post .atlas .sale-bag li {display:grid;grid-template-columns:minmax(0,2fr) 1fr 1fr minmax(0,1.32fr);gap:.65em;align-items:center;padding:.68em 0}
#post .sale-bag li>div,#post .sale-bag li>label {display:flex;gap:.5em;align-items:center;min-width:0}
#post .sale-bag li>div span {overflow-wrap:anywhere}
#post .sale-bag li>div img {max-width:2.8em;max-height:2.8em}
#post .sale-bag li>label>span {flex:none}
#post .sale-bag li>label input {max-width:9em}
#post .market-desk .sale-steps {counter-reset:stage;display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,18em),1fr));gap:.8em 1.2em}
#body-wrap #post .atlas .market-desk .sale-steps li {padding:.9em .2em;overflow-wrap:anywhere;counter-increment:stage}
#post .market-desk .sale-steps li>div {font-size:.9em;color:var(--muted);margin-bottom:.24em}
#post .sale-steps li>div:before {content:counter(stage,decimal-leading-zero);font-weight:700;color:var(--accent-ink);margin-right:.75em}
#post .sale-steps nav {display:flex;flex-wrap:wrap;gap:.4em .86em;font-size:.92em;margin-top:.35em}
@container market (max-width:46em) {
 #post .market-desk .tool-form fieldset>div,#post .market-desk .sale-compare {grid-template-columns:repeat(2,minmax(0,1fr))}
 #post .market-desk .sale-list li>a {grid-template-columns:3em minmax(0,1fr) minmax(0,.82fr);padding:.82em 0;column-gap:.52em}
 #post .sale-list li>a>span:nth-of-type(3) {grid-column:2;text-align:left}
 #post .sale-list li>a>span:nth-of-type(n+3) {font-size:.9em}
 #post .sale-list a>span.sale-figure {grid-column:2/-1;text-align:left}
 #post .sale-cover {grid-template-columns:4em minmax(0,1fr);gap:.5em;padding:.8em 0}
 #post .sale-cover>div:last-child {grid-column:2;text-align:left}
 #post .sale-cover strong {display:inline;margin-left:.45em;font-size:1.4em}
 #body-wrap #post .atlas .sale-bag li {grid-template-columns:minmax(0,1.2fr) minmax(0,1fr);gap:.35em}
 #post .sale-bag li>label {grid-column:2;grid-row:1}
 #post .sale-bag li>span {font-size:.89em}
 #post .sale-bag li>div img {max-width:2.1em}
 #post .sale-bag li>label>span {font-size:.83em}
}
@container market (max-width:29em) {
 #post .market-desk .sale-form fieldset>div, #post #warehouse fieldset>div {grid-template-columns:repeat(2,minmax(0,1fr));gap:.65em}
 #post .market-desk #counter>fieldset:first-of-type label:first-child {grid-column:1/-1}
 #post .sale-events li>a {grid-template-columns:minmax(0,1fr) auto;font-size:.9em;gap:.55em;padding-inline:0}
 #post .sale-events li small {display:block;text-align:right}
}
@media(hover:hover) and (prefers-reduced-motion:no-preference) {
 #post .market-desk .sale-list img {transition:transform .38s cubic-bezier(.16,.87,.23,1.32)}
 #post .sale-list li>a:is(:hover,:focus-visible) img {transform:translateY(-4px) rotate(-6deg) scale(1.14)}
}
)atlas"
R"atlas(
#post .medal-tag {font-size:.86em;display:inline-flex;align-items:center;gap:.25em;font-weight:650;color:var(--rank)}
#post .medal-tag.rank1 {--rank:light-dark(#9b522c,#edb095)}
#post .medal-tag.rank2 {--rank:light-dark(#49627c,#b7d2ef)}
#post .medal-tag.rank3 {--rank:light-dark(#8f620d,#f5d382)}
#post .atlas-card>.medal-tag {min-width:2.5em;flex:0 0 auto;justify-content:center;font-size:.89em}
#post :is(#journal,#badge-plan,.honor-set) {scroll-margin-top:7rem}
#post .honor-line {scroll-margin-top:12rem}
#post .honor-modes a,#post .honor-modes a>span {display:inline-flex;align-items:center;gap:.32em}
#post #journal .ink-settings:not([hidden]),#post .ink-settings label {display:flex;align-items:center;gap:.6em;flex-wrap:wrap}
#post #journal .ink-settings {gap:1em 1.8em;margin:.8em 0}
#post .ink-settings select {width:auto;padding:.45em 1.2em .45em .65em;border:1px solid var(--rule);border-radius:.6em;background-color:var(--wash);color:inherit;font-size:1em}
#post .ink-settings [data-ink-error] {color:var(--muted)}
#post #journal .journal-stack {display:flex;flex-direction:column;reading-flow:flex-visual;counter-reset:medals 0 score 0;overflow:visible}
#post #journal .ink-settings .folio-help {flex-basis:100%;color:var(--muted);font-size:.88em;line-height:1.65}
#post #journal .ink-settings:has([data-ink-error]:not([hidden])) .folio-help,#post #journal .ink-settings label[hidden] {display:none}
#post .honor-set h3 small {display:inline-block;font-weight:500;font-size:.7em;color:var(--muted);margin-left:.8em}
#post #journal .honor-line {display:grid;grid-template-columns:3em minmax(0,1fr) max-content;gap:.2em .68em;align-items:center;border-top:1px dashed var(--rule);line-height:1.6;padding:.72em .3em;position:relative;margin:0;transition:background .32s}
#post #journal .honor-line:target {background:var(--wash);box-shadow:inset 3px 0 var(--accent-ink)}
#post #journal .honor-line a {min-width:0;overflow-wrap:anywhere;color:inherit;border:none;display:grid;gap:.22em;line-height:1.6}
#post .honor-line a b {font-weight:650;transition:color .22s}
#post #journal .honor-line a span {font-size:.88em;color:var(--muted)}
#post #journal .honor-line>a:is(:hover,:focus-visible) b {color:var(--accent-ink);text-decoration:underline;text-underline-offset:.26em}
#post #journal .honor-line>div {display:flex;align-items:center;justify-content:flex-end;gap:.75em;font-size:.96em;font-variant-numeric:tabular-nums}
#post #journal .honor-line>div>span:last-child {min-width:2.2em;text-align:right}
#post #journal .honor-line>label {width:2.85em;height:2.85em;cursor:pointer;display:grid;place-items:center;position:relative;isolation:isolate}
#post #journal :is(.ink-settings,.honor-line) input[type=checkbox] {display:inline-block;width:1.34rem;height:1.34rem;opacity:1;visibility:inherit;position:static;clip-path:none;cursor:pointer;accent-color:var(--accent-ink);margin:0}
#post #journal .honor-line input[data-ink] {appearance:none;box-sizing:border-box;min-height:0;min-width:0;padding:0;height:1.36rem;width:1.36rem;display:grid;place-items:center;border:1.5px solid var(--muted);border-radius:50%;background-color:transparent;transition:background-color .2s}
#post #journal .honor-line input[data-ink]:focus-visible {outline:2px solid var(--accent-ink);outline-offset:3px}
#post #journal .honor-line input[data-ink]:checked {border-color:var(--accent-ink);background-color:var(--accent-ink);box-shadow:0 3px 9px #26585e19}
#post #journal .honor-line input[data-ink]:checked:after {display:block;content:'';width:.65em;height:.32em;transform:rotate(-47deg) translate(1px,-1px);border-left:2px solid light-dark(white,#182634);border-bottom:2px solid light-dark(white,#182634)}
#post #journal .honor-line:has(input:checked) {counter-increment:medals 1 score var(--points)}
#post #journal .honor-line:has(input:checked) a b {text-decoration:line-through;color:var(--muted)}
#post #journal .journal-gauge {position:sticky;top:4.3rem;z-index:5;display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:.55em 1em;padding:.7em .4em;order:-1;background:var(--efu-card-bg,light-dark(#fff,#1c2631));border-block:1px solid var(--rule)}
#post .ink-amount,#post .ink-switch {display:flex;gap:.25em;align-items:center;flex-wrap:wrap}
#post .ink-amount {gap:.8em;font-variant-numeric:tabular-nums;color:var(--muted);font-size:.88em}
#post .ink-count:before,#post .ink-score:before {color:var(--accent-ink);font-size:1.32em}
#post .ink-count:before {content:counter(medals)}
#post .ink-score:before {content:counter(score)}
#post .ink-switch label {display:flex;margin:0;cursor:pointer;position:relative}
#post #journal .ink-switch input {position:absolute;opacity:0;width:100%;height:100%;margin:0;cursor:pointer}
#post .ink-switch label>span {display:inline-block;padding:.4em .82em;border-radius:1.2em;font-size:.92em;line-height:1.5}
#post .ink-switch :checked+span {background:var(--wash);color:var(--accent-ink);font-weight:700}
#post .ink-switch :focus-visible+span {outline:2px solid var(--accent-ink)}
#post #journal .journal-stack:has([value=todo]:checked) :is(.honor-line:has([data-ink]:checked),.honor-set:not(:has([data-ink]:not(:checked)))),
#post #journal .journal-stack:has([value=done]:checked) :is(.honor-line:not(:has([data-ink]:checked)),.honor-set:not(:has([data-ink]:checked))) {position:absolute;visibility:hidden;overflow:hidden;width:0;height:0;border:0;padding:0;margin:0}
#post .ink-none {display:none}
#post .journal-stack:not(:has([data-ink]:checked)):has([value=done]:checked) .ink-none,
#post .journal-stack:not(:has([data-ink]:not(:checked))):has([value=todo]:checked) .ink-none {display:block}
#post #badge-plan .prize-lookup {align-items:end;display:flex;flex-wrap:wrap;gap:.68em 1.4em}
#post #badge-plan .prize-lookup label {min-width:0}
#post #badge-plan .prize-lookup input {width:min(11em,100%)}
@media (max-width:650px) {
 #post #journal .honor-line {grid-template-columns:2.4em minmax(0,1fr);gap:.2em .52em;padding:.78em 0}
 #post #journal .honor-line>div {grid-column:2;justify-content:flex-start;font-size:.87em}
 #post #journal .journal-gauge {top:3.45rem;gap:.28em .6em;padding:.5em 0}
 #post .ink-switch label>span {padding:.56em .75em}
 #post .honor-modes {font-size:.93em}
 #post #journal .ink-settings {font-size:.94em;gap:.55em 1em}
}
@media (prefers-reduced-motion:no-preference) {
 #post #journal .honor-line input:focus:checked+i {position:absolute;pointer-events:none;inset:0;background:
 radial-gradient(ellipse 1.5px 4px at 50% 8%,var(--accent-ink) 89%,transparent),
 radial-gradient(ellipse 1.5px 4px at 50% 92%,#d3a454 89%,transparent),
 radial-gradient(ellipse 4px 1.5px at 8% 50%,#d3a454 89%,transparent),
 radial-gradient(ellipse 4px 1.5px at 92% 50%,var(--accent-ink) 89%,transparent),
 radial-gradient(circle 2px at 80% 20%,#9d90c9 90%,transparent),
 radial-gradient(circle 2px at 20% 80%,#9d90c9 90%,transparent),
 radial-gradient(circle 1.5px at 20% 20%,#e2ae5e 90%,transparent),
 radial-gradient(circle 1.5px at 80% 80%,#e2ae5e 90%,transparent);animation:medal-burst .58s both cubic-bezier(.2,.72,.16,1)}
 #post #journal .honor-line input:focus:checked {animation:medal-tick .38s both}
 @keyframes medal-tick {0%{transform:scale(.84)}60%{transform:scale(1.17)}100%{transform:none}}
 @keyframes medal-burst {0%{transform:scale(.32) rotate(-25deg);opacity:0}35%{opacity:.96}85%,100%{transform:scale(1.38) rotate(18deg);opacity:0}}
}
)atlas"
R"atlas(
.manual-entry{max-width:48rem;margin:1rem auto;line-height:1.86;overflow-wrap:anywhere}
.manual-art{margin:1.1em 0}.manual-art img{display:block;margin:auto;max-width:100%;max-height:55vh;object-fit:contain;border-radius:1em}
.manual-emblem{display:flex;align-items:center;justify-content:center;min-width:2.8em}
.manual-controls{display:flex;align-items:center;gap:.45em;flex-wrap:wrap}
.manual-controls label{cursor:pointer;font-weight:650;border-radius:1.25em;padding:.42em 1em;transition:background .25s}
.manual-controls :checked+label{background:color-mix(in srgb,currentColor 12%,transparent)}
.manual-controls :focus-visible+label{outline:2px solid currentColor}
.manual-controls p{display:none;flex-basis:100%;order:2;margin:.5em 0}
.manual-controls :checked+label+p{display:block}
)atlas"
R"atlas(
.encounter-pool{padding:0;margin:.5rem 0;list-style:none}
.encounter-pool>li{display:grid;grid-template-columns:minmax(3.65em,auto) minmax(0,1fr);padding:.4rem;gap:.45em}
.encounter-pool>li>div{display:flex;align-items:center;gap:.55em;flex-wrap:wrap;grid-column:2;overflow-wrap:anywhere}
.encounter-pool a,.encounter-pool b{display:inline-flex;align-items:center;gap:.4em}.encounter-pool small{opacity:.78;margin-left:auto}
#spoils,#drop-sources{scroll-margin-top:6em}
@media(max-width:480px){.encounter-pool>li,.encounter-pool>li>div{display:block}.encounter-pool small{display:block}}
)atlas"
R"atlas(
#post .reading-document .source-facts{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,19rem),1fr));gap:.5em 1.6em;text-align:left;clear:both}
#post .source-facts>div{min-width:0;overflow-wrap:anywhere;border-block-end:1px dashed var(--cut);padding:.45em 0}
#post .source-facts dd{line-height:1.9;min-width:0}
#post .source-cover{margin:0 auto 1em;text-align:center}
#post .source-cover img{object-fit:contain;background:none;box-shadow:none}
#post .source-lineup{border-block-start:1px dashed var(--cut);padding-block:1em}
#post .source-lineup>div{display:flex;align-items:center;flex-wrap:wrap;gap:.7em 1em}
#post .source-lineup>div>a:last-child{margin-inline-start:auto;min-height:38px;display:inline-flex;align-items:center}
#post .source-lineup p{font-size:.9em;color:var(--efu-secondtext);margin:.42em 0 0}
#post .source-lineup p a{margin-inline-end:1em}
@media(max-width:560px){
 #post .source-lineup>div{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:.5em}
 #post .source-lineup>div .teammate{flex-direction:column;justify-self:center}
 #post .source-lineup>div>a:last-child{grid-column:1/-1;justify-self:center;margin:0}
}
)atlas"
R"atlas(
#post .atlas .source-facts>div{grid-template-columns:minmax(5.8em,28%) minmax(0,1fr);gap:.7rem}
#post .atlas .source-facts dt{word-break:normal;text-wrap:balance}
#post .atlas .source-facts dd a{color:var(--efu-theme);text-underline-offset:.25em}
#post .atlas .calendar-facts>div{grid-template-columns:minmax(0,1fr) minmax(11.6rem,auto);align-items:center}
#post .atlas .calendar-facts time{display:block;font-variant-numeric:tabular-nums;font-size:.89em;color:var(--efu-secondtext)}
#post .atlas .calendar-facts dd b{font-size:.95em;font-weight:540}
@media(max-width:520px){#post .atlas .calendar-facts>div{display:block;padding:.85em 0}#post .atlas .calendar-facts dt{margin-bottom:.25em;font-size:1.09em}#post .atlas .calendar-facts dd{display:flex;column-gap:.75em;align-items:baseline;flex-wrap:wrap}#post .atlas .calendar-facts time{white-space:nowrap}#post .atlas .source-facts:not(.calendar-facts)>div{grid-template-columns:minmax(4.3em,25%) minmax(0,1fr)}}
)atlas"
R"atlas(
#post .course-result{scroll-margin-top:6rem}
#post .course ol.course-items{list-style:none;margin:.8rem 0;padding:0;font-variant-numeric:tabular-nums}
#post .course ol.course-items>li{display:grid;grid-template-columns:minmax(0,1fr) minmax(5em,auto) minmax(5em,8em) minmax(5em,auto);align-items:center;gap:1em;border-bottom:1px solid var(--rule);padding:.52em 0;margin:0;text-align:right}
#post .course .course-items>li>*:first-child{text-align:left}
#post .course .course-items>li::before{display:none}
#post .course-items small{display:block;color:var(--efu-secondtext);line-height:1.45}
#post .course-items strong{color:var(--accent-ink)}
#post .course-items label{display:block}
#post .course-items input{text-align:right}
@media(max-width:650px){
#post .course fieldset>div{grid-template-columns:repeat(2,minmax(0,1fr))}
#post .course fieldset>div>label:last-child{grid-column:1/-1}
#post .course ol.course-items>li{grid-template-columns:repeat(3,minmax(0,1fr));gap:.4em;font-size:.95em}
#post .course ol.course-items>li>*:first-child{grid-column:1/-1}
#post .course ol.course-items>li:first-child>span:first-child{display:none}
}
)atlas"
R"atlas(
#post .map-course,#post .map-courses{scroll-margin-top:5rem}
#post .map-courses{margin-block:.8rem 1rem;padding-block:.5rem;border-block:1px solid var(--rule)}
#post .map-courses summary{color:var(--accent-ink);cursor:pointer;font-weight:700}
#post .map-courses h4{margin:.5rem 0 0;font-size:.95rem}
#post .map-courses .atlas-links{margin:.5rem 0 .9rem}
#post .map-courses small{font-variant-numeric:tabular-nums;color:var(--efu-secondtext)}
)atlas"
R"atlas(
#post .combined-facts .source-credit{display:block;font-size:.76em;line-height:1.6;overflow-wrap:anywhere;color:var(--muted)}
#post .reading-compare.combined-facts>div{display:block}
#post .atlas .combined-facts .reference-section{padding:.24em 0;margin:0;background:transparent;border:0;border-top:1px dashed var(--cut)}
#post .atlas .combined-facts .reference-section>summary{padding:.9em .18em;cursor:pointer}
#post .atlas .combined-facts .source-facts{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(23em,100%),1fr));align-items:start;gap:0 1.75em}
#post .atlas .combined-facts .source-facts>div{grid-template-columns:minmax(5.8em,26%) minmax(0,1fr);align-items:start;row-gap:.2em;border:0;padding:.6em .12em}
#post .atlas .source-facts .party-trial{display:flex;flex-wrap:wrap;gap:0 1em;margin-top:.2rem}
#post .atlas .source-facts .party-trial a{display:inline-flex;align-items:center;min-height:2.35em;white-space:nowrap}
#post .atlas .source-facts dd a{overflow-wrap:normal;word-break:normal}
#post .combined-facts .atlas-facts dd{margin:0;overflow-wrap:anywhere}
#post .initial-job{margin:1em 0;padding:.8em 0;border-block:1px dashed var(--cut);line-height:1.9}
#post .initial-job .source-credit{font-size:.8em}
#post .combined-facts>summary{cursor:pointer;font-weight:700;margin:1em 0}
@media(max-width:540px){#post .atlas .reading-document .source-facts>div,#post .atlas .combined-facts .source-facts>div{grid-template-columns:minmax(0,1fr);gap:.25em;padding:.75em 0}#post .atlas .combined-facts .source-facts>div{border-bottom:1px dotted var(--cut)}#post .atlas .source-facts dd a{overflow-wrap:anywhere}#post .atlas .source-facts .party-trial a{min-height:2.75em}}
)atlas"
R"atlas(
#post .atlas .initial-job{display:flex;align-items:baseline;flex-wrap:wrap;gap:.1em 1em}
#post .atlas .initial-job>span{display:inline-block;font-variant-numeric:tabular-nums;text-wrap:balance}
#post .atlas .initial-job .source-credit{white-space:nowrap}
#post .atlas .lab-guide,#post .atlas .lab-parties{margin:.9em 0;text-align:start}
#post .atlas :is(.lab-unit,.lab-party){border:0;border-top:1px dashed var(--cut);margin:0;padding:.2em 0;background:none;min-width:0}
#post .atlas :is(.lab-unit,.lab-party)>summary{padding:.85em 0;overflow-wrap:anywhere;line-height:1.65}
#post .atlas .lab-unit summary small{font-weight:450;color:var(--efu-secondtext)}
#post .atlas .lab-unit .lab-count{white-space:nowrap;margin-inline-start:auto;font-variant-numeric:tabular-nums}
#post .atlas .lab-unit summary span{min-width:0;line-height:1.65}
#post .atlas #sheet-match{scroll-margin-top:6em}
#post .atlas .lab-search{width:100%;margin:.5em 0 1.25em}
#post .atlas .lab-search input{min-width:0;flex:1 1 9em}
#post .atlas .lab-search :is(a,button){flex:none;white-space:nowrap}
#post .atlas .lab-unit table{display:table;width:100%;table-layout:fixed;border-collapse:collapse;white-space:normal;background:none;margin:.5em 0 1.25em}
#post .atlas .lab-unit :is(th,td){line-height:1.68;padding:.72em .56em;border:0;border-bottom:1px solid var(--cut);vertical-align:middle;word-break:normal;overflow-wrap:anywhere;color:inherit;text-align:start;background:none;font-variant-numeric:tabular-nums}
#post .atlas .lab-unit :is(thead th,td:first-child){font-weight:650}
#post .atlas .lab-unit tr{background:none}
#post .atlas .lab-unit tr:is(:focus-within,:hover){background:color-mix(in srgb,var(--efu-theme) 6%,transparent)}
#post .atlas .lab-slots{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));margin:.55em 0}
#post .atlas .lab-slots section{min-width:0;display:flex;flex-direction:column;gap:.3em;align-items:start;padding-inline:.55em}
#post .atlas .lab-slots section+section{border-inline-start:1px dashed var(--cut)}
#post .atlas .lab-slots section>b{font-size:.89em;color:var(--efu-theme);margin-bottom:.5em}
#body-wrap #post .atlas :is(.lab-slots,.lab-unit) .teammate{max-width:100%;overflow-wrap:anywhere;font-size:.94em;line-height:1.45;margin:0;text-wrap:balance;white-space:normal}
#body-wrap #post .atlas :is(.lab-slots,.lab-unit) .teammate img{flex:0 0 auto;width:40px;height:40px}
#post .atlas .lab-guide .party-trial{display:block;margin-top:.6em}
#post .atlas .lab-guide .party-trial a{white-space:nowrap;margin-inline-end:1em}
@media(max-width:760px){
#post .atlas .lab-unit table,#post .atlas .lab-unit tbody,#post .atlas .lab-unit tr{display:block}
#post .atlas .lab-unit thead{display:none}
#post .atlas .lab-unit summary span small{display:block}
#post .atlas .lab-unit tr{border-block-end:1px solid var(--cut);padding:.6em 0}
#post .atlas .lab-unit td{display:block;border:none;padding:.34em 0}
#post .atlas .lab-unit td::before{display:block;content:attr(data-col);font-size:.85em;line-height:1.5;margin-bottom:.18em;color:var(--efu-secondtext)}
#body-wrap #post .atlas .lab-slots .teammate{flex-direction:column;align-items:center;justify-content:start;min-height:6.4em;gap:.22em}
#post .atlas .lab-slots section{align-items:center;text-align:center;font-size:.95em;padding-inline:.28em}
#post .atlas .lab-party .fill-actions{gap:.35em 1em}}

)atlas"
R"atlas(
#post .life-directory {padding-bottom:.6rem;border-bottom:1px solid var(--rule)}
#post .life-chapters {display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:0 2.4rem}
#post .life-chapters>section {padding:.9rem 0;border-bottom:1px dotted var(--rule)}
#body-wrap #post .life-chapters h3 {margin:0 0 .35em}
#post .life-chapters h3 a {display:flex;justify-content:space-between;align-items:baseline;gap:.5em}
#body-wrap #post .life-chapters h3 a img {width:42px;height:42px;display:inline-block;vertical-align:middle;margin:0 .45em 0 0;object-fit:contain}
#body-wrap #post .life-chapters h3 a {align-items:center;min-height:44px}
#post .life-chapters small {font-weight:500;font-size:.78em;font-variant-numeric:tabular-nums}
#body-wrap #post .atlas .life-chapters nav {gap:.1em .8em;font-size:.9em;margin:0}
#post .life-intro {display:flex;gap:.9em;align-items:center;margin-block:1.35em .6em;scroll-margin-top:5rem}
#body-wrap #post .life-intro :is(h2,h3,p) {margin:0;line-height:1.6}
#post .life-intro img {object-fit:contain;max-width:24%;height:auto}
#post .life-spec dl {display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,240px),1fr));gap:.1rem 2rem;margin:1rem 0}
#post .life-spec dl>div {display:flex;align-items:center;justify-content:space-between;gap:.8rem;padding:.65rem 0;border-bottom:1px dotted var(--rule)}
#post .life-spec dd .atlas-links {justify-content:flex-end;gap:0 .8em;font-size:.9em}
#post .life-spec dt {flex-shrink:0;max-width:40%;color:var(--efu-secondtext);font-weight:400}
#post .life-spec dd {margin:0;text-align:right;font-variant-numeric:tabular-nums}
#post .life-parts {display:flex;align-items:baseline;gap:.7rem 1.2rem;flex-wrap:wrap}
#post .life-parts span {font-variant-numeric:tabular-nums}
#post .life-hint {color:var(--accent-ink);font-size:.96em}
#post .life-star p {font-variant-numeric:tabular-nums}
#body-wrap #post .life-planner .tool-form fieldset>div {grid-template-columns:repeat(auto-fit,minmax(min(100%,196px),1fr));align-items:end}
#body-wrap #post .life-planner .life-picker fieldset>div {grid-template-columns:minmax(0,1fr) auto;align-items:end}
#body-wrap #post .life-planner .life-form :is(.life-check,.life-route label) {display:flex;align-items:center;gap:.5em;min-height:44px;cursor:pointer;line-height:1.4}
#body-wrap #post .atlas form.life-form input[type=checkbox] {width:1.2rem;height:1.2rem;accent-color:var(--accent-ink);padding:0;margin:0;appearance:auto;flex:none}
#body-wrap #post .life-route {padding:0;list-style:none;counter-reset:step}
#body-wrap #post .life-route li {list-style:none;display:grid;position:relative;padding:.8em 0;grid-template-columns:2em minmax(0,1fr) auto;gap:.8em;align-items:center;counter-increment:step}
#body-wrap #post .life-route li::before {content:counter(step,decimal-leading-zero);position:static;line-height:2;width:2em;height:2em;font-size:.95em;font-weight:650;transform:none;color:var(--accent-ink);background:var(--wash);border-radius:50%;text-align:center}
#post .life-route li:not(:last-child)::after {content:"";position:absolute;top:calc(50% + 1.1em);height:calc(50% - 1.1em);left:.95em;border-left:1px dashed var(--rule)}
#post .life-route li+li {border-top:1px dotted var(--rule)}
#post .life-route small {color:var(--accent-ink);white-space:nowrap;margin-left:.8em}
#post .life-route .done strong {font-weight:450}
#post .life-route li>div>span {display:block;font-size:.88em;color:var(--efu-secondtext)}
#body-wrap #post .tool-form>.life-cost {display:block;margin:1em 0;font-variant-numeric:tabular-nums}
#post .life-cost>div {display:grid;grid-template-columns:minmax(0,2fr) 1fr 1.25fr 1fr 1fr;gap:.7em;align-items:center;padding:.75em 0;border-bottom:1px solid var(--rule);overflow-wrap:anywhere}
#post .life-cost :is(.life-head,.life-line)>:not(:first-child) {text-align:center}
#post .life-cost.direct>div {grid-template-columns:minmax(0,2fr) 1fr 1.25fr 1fr}
#body-wrap #post .life-cost.direct>div>:nth-child(4) {display:none}
#body-wrap #post .life-form .budget-result h3 span {white-space:nowrap}
#post .life-cost .life-head {font-size:.91em;color:var(--efu-secondtext)}
#post .life-cost .life-line>div {display:flex;flex-direction:column;align-items:flex-start;gap:.2em}
#post .life-cost strong {color:var(--accent-ink)}
#body-wrap #post :is(.life-spec,.life-line) a img {display:inline-block;width:34px;height:34px;object-fit:contain;vertical-align:middle;margin:0 .45em 0 0}
@media(max-width:760px) {
 #post .life-chapters {grid-template-columns:minmax(0,1fr)}
 #post .life-cost .life-head {display:none}
 #post .life-cost .life-line {grid-template-columns:1fr 1.45fr 1fr 1fr;gap:.35rem}
 #post .life-cost.direct .life-line {grid-template-columns:1fr 1.6fr 1fr}
 #post .life-form .budget-result h3 {font-size:1.14em}
 #post .life-line>div {grid-column:1/-1}
 #post .life-line [data-col]::before {content:attr(data-col);display:block;color:var(--efu-secondtext);font-size:.8rem;font-weight:400;line-height:1.5}
 #body-wrap #post .life-cost .life-line [data-col] {display:grid;grid-template-rows:auto 2.8rem;align-items:center;gap:.2rem;line-height:1.15}
 #body-wrap #post .atlas form.life-form .life-line input {padding:.25em}
 #body-wrap #post .life-route li {gap:.5em}
}
@media(max-width:460px) {
 #body-wrap #post .life-planner .life-picker fieldset>div {grid-template-columns:minmax(0,1fr)}
 #post .life-route small {display:block;margin:0}
}
)atlas"
R"atlas(
#post .roster-shelf {margin:1em 0}
#body-wrap #post .roster-line>summary {line-height:1.75}
#post .roster-line summary small {margin-left:.7em;white-space:nowrap;color:var(--efu-secondtext);font-weight:400}
#post .roster-review {margin:1rem 0}
#post :is(.roster-actors,.roster-focus,.roster-choices) {display:flex;gap:.7rem 1.1rem;flex-wrap:wrap;align-items:center;margin:.65rem 0}
#body-wrap #post :is(.roster-actors,.roster-focus,.roster-choices) :is(.teammate,a) {display:inline-flex;align-items:center;gap:.42rem;max-width:100%;min-height:2.55em;line-height:1.5;overflow-wrap:anywhere}
#body-wrap #post :is(.roster-actors,.roster-focus,.roster-choices) img {width:44px;height:44px;vertical-align:middle;object-fit:contain;margin:0;padding:0}
#post .roster-choices>span {display:flex;align-items:flex-start;flex-direction:column;gap:.16em}
#body-wrap #post .roster-line h4 {margin:1rem 0 .25rem;color:var(--efu-secondtext);font-size:.95em}
#body-wrap #post .roster-matches .roster-play {margin:.35em 0}
#body-wrap #post .roster-line p.atlas-meta {font-size:.8em;margin:.5rem 0}
#post .roster-line .roster-choices>span>a:not(.teammate) {padding:.2rem .5rem;background:var(--wash);border-radius:.6rem;font-size:.9em}
#post .roster-steps>li {padding:.4em 0;border-bottom:1px dotted var(--rule)}
#post .roster-rank {display:grid;grid-template-columns:4.5rem minmax(0,1fr);align-items:baseline;border-top:1px dotted var(--rule);padding-block:.45em}
#body-wrap #post .roster-rank h3 {margin:0}
#body-wrap #post .atlas .roster-factor {gap:.6rem;margin:.4em 0;padding:.5em 0;border-bottom:1px dotted var(--rule)}
#post .roster-gifts ul {display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,245px),1fr));padding:0;gap:.4em 1rem}
#body-wrap #post .roster-gifts li {display:flex;align-items:center;justify-content:space-between;gap:.65rem;flex-wrap:wrap;list-style:none;min-height:2.6em;border-bottom:1px dotted var(--rule)}
#body-wrap #post .roster-gifts li::before {display:none}
#post .roster-gifts li code {user-select:all;overflow-wrap:anywhere}
@media(max-width:650px){
 #post .roster-rank {grid-template-columns:minmax(0,1fr)}
 #post .roster-actors,#post .roster-choices {gap:.5rem .8rem}
 #body-wrap #post :is(.roster-actors,.roster-focus,.roster-choices) img {width:36px;height:36px}
 #body-wrap #post .roster-line summary {font-size:.96em}
 #body-wrap #post .atlas .roster-factor {gap:.2rem .6rem}
}
)atlas"
R"atlas(
#post .roster-line {container-type:inline-size}
#post .roster-line[open] {padding-bottom:.5em}
#body-wrap #post .roster-line .roster-hint {margin:.75em 0;padding:.6em 1em;border-inline-start:.2em solid var(--efu-main);background:var(--wash);border-radius:0 .8em .8em 0;font-size:.94em;line-height:1.8}
#post .roster-actors>span {display:inline-flex;align-items:center;gap:.3em}
#post .roster-actors .roster-lead {font-weight:650;color:var(--accent-ink);font-size:max(.84em,13px);white-space:nowrap}
#post .roster-line .roster-choices {align-items:flex-start}
#post .roster-line .roster-slot>span {flex-direction:row;align-items:center;flex-wrap:wrap;gap:.4em}
#post .roster-line .roster-slot {display:grid;grid-template-columns:1fr;gap:.25em}
#body-wrap #post .roster-line .roster-slot>span>a.teammate {flex:0 1 10rem}
#body-wrap #post .roster-line .roster-slot>span>a:not(.teammate) {min-height:2.8em;justify-content:center;padding-inline:.85em}
#post .roster-line .roster-slot>span+span {border-top:1px dotted var(--rule);padding-top:.25em}
#body-wrap #post .roster-line .roster-slot a:not(.teammate):is(:hover,:focus-visible) {background:var(--efu-main);color:var(--efu-white)}
@container (max-width:530px) {
 #post .roster-line .roster-slot {display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,7.25rem),1fr));gap:.7em}
 #post .roster-line .roster-slot>span {flex-direction:column;align-items:stretch;gap:.3em}
 #body-wrap #post .roster-line .roster-slot>span>a.teammate {flex:auto}
 #post .roster-line .roster-slot>span+span {border-top:none;padding-top:0}
 #body-wrap #post .roster-line .roster-slot>span>a:not(.teammate) {padding-inline:.35em;min-height:44px}
}
)atlas"
R"atlas(
#post .atlas :is(#rates,#notice,#capture,.catch-result){scroll-margin-block-start:5.1rem;min-width:0}
#post .catch-form fieldset:first-of-type label:nth-child(-n+2){grid-column:span 2}
#post .catch-form fieldset:last-of-type>div,#post .score-form fieldset>div{grid-template-columns:repeat(3,minmax(0,1fr));align-items:end}
#post .catch-result{margin-top:1.85em;border-top:1px solid var(--rule);padding-top:.9em}
#post .catch-result>header{display:flex;gap:1.1rem;align-items:center}
#post .catch-result>header :is(p,h3){margin:0}
#post .catch-result>header img{width:clamp(62px,15vw,94px);object-fit:contain}
#post .catch-result>header p,#post .rate-index,#post .rate-aside{font-size:.91em;color:var(--efu-secondtext)}
#post .rate-readout{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:.55rem 1rem;margin:1.3em 0}
#post .rate-readout>div{display:flex;flex-direction:column;justify-content:space-between;gap:.5em}
#post .rate-readout dt{font-size:.9em;color:var(--efu-secondtext);line-height:1.55}
#post .rate-readout dd{margin:0;font-variant-numeric:tabular-nums;font-size:clamp(1.2rem,2.25vw,1.8rem);line-height:1.22;font-weight:650;color:var(--accent-ink)}
#post .catch-steps,#post .rate-cards{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,12rem),1fr));gap:.75em 1.3rem;padding:.35rem 0}
#post .catch-steps li{margin-left:1.8rem;padding:.1em;list-style:decimal}
#post .catch-steps small{display:block;font-variant-numeric:tabular-nums}
#post .rate-cards a{display:flex;flex-wrap:wrap;gap:.2em 1em;justify-content:space-between}
#post .rate-nav{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,14em),1fr));gap:0 1.6em;line-height:1.6;font-size:.93em;margin:1.2rem 0}
#post .rate-nav a{display:flex;align-items:center;padding:.63em 0;border-bottom:1px dashed var(--rule);justify-content:space-between;gap:.55em}
#post .rate-nav a[aria-current]{font-weight:700;color:var(--accent-ink);border-bottom:1px solid}
#post .atlas .rate-nav small{font-variant-numeric:tabular-nums;white-space:nowrap;flex-shrink:0}
#body-wrap #post .atlas .rate-jump{display:flex;align-items:center;gap:.3em;margin:0}
#body-wrap #post .atlas .rate-jump input{width:4.25em;min-width:0;padding:.4em 0;text-align:center;border:0;border-bottom:1px solid var(--rule);font-size:1rem;background:none;color:inherit}
#body-wrap #post .atlas .rate-jump button{min-height:40px;padding:.3em .6em;color:var(--accent-ink);background:transparent}
#post .rate-subjects{display:flex;flex-wrap:wrap;gap:.44em 1.25em;line-height:1.85}
#post .rate-subjects span{font-size:.92em}
#post .rate-index,#body-wrap #post .atlas .rate-filter{display:flex;align-items:center;gap:.65rem;flex-wrap:wrap;width:100%;margin:.7em 0}
#post .rate-index{justify-content:space-between}
#body-wrap #post .atlas .rate-filter input{width:auto;min-width:0;flex:1 1 9em;border:0;border-bottom:1px solid var(--rule);padding:.65em .35em;color:inherit;background:transparent}
#post .rate-scroll{overflow:auto;max-width:100%;margin:.5em 0}
#body-wrap #post .atlas .rate-sheet{display:table;width:100%;margin:0;border-collapse:collapse;border:0;text-align:left;font-variant-numeric:tabular-nums;font-size:.9em;line-height:1.6}
#body-wrap #post .atlas .rate-sheet :is(td,th){border:0;border-bottom:1px solid var(--rule);padding:.83em .6em;background:none;text-align:left;vertical-align:middle;min-width:4em}
#body-wrap #post .atlas .rate-sheet th{font-weight:650;color:var(--accent-ink);background:color-mix(in srgb,var(--accent-ink) 6%,transparent)}
#body-wrap #post .atlas .rate-sheet td.num{white-space:nowrap;text-align:right}
#post .rate-sheet tbody tr{background:none;transition:background-color .25s}
#post .rate-sheet tbody tr:is(:hover,:focus-within){background:color-mix(in srgb,var(--accent-ink) 6%,transparent)}
#post .rate-pages{margin:0}
#post .rate-pages a{text-align:center;min-width:1.8em;font-variant-numeric:tabular-nums}
@media(max-width:710px){
#post .rate-readout{grid-template-columns:minmax(0,1fr);gap:.7rem}
#post .rate-readout>div{flex-direction:row;align-items:baseline}
#post .rate-readout dd{text-align:right;font-size:1.23rem}
#post .catch-form fieldset:last-of-type>div,#post .score-form fieldset>div{grid-template-columns:repeat(2,minmax(0,1fr))}
#post .score-form button{grid-column:span 2}
#body-wrap #post .atlas .rate-sheet,#body-wrap #post .atlas .rate-sheet :is(tbody,tr){display:block}
#body-wrap #post .atlas .rate-sheet thead{position:absolute;width:1px;height:1px;overflow:hidden;clip-path:inset(50%)}
#body-wrap #post .atlas .rate-sheet tr{padding:.45em 0;border-top:1px solid var(--rule)}
#body-wrap #post .atlas .rate-sheet td{display:grid;grid-template-columns:minmax(0,38%) minmax(0,1fr);gap:.7em;padding:.3em 0;border:0;text-align:right;white-space:normal;overflow-wrap:anywhere}
#body-wrap #post .atlas .rate-sheet td:before{content:attr(data-field);color:var(--efu-secondtext);font-size:.9em;text-align:left}
#post .rate-index .rate-pages{gap:.35em}
#post .rate-subjects{gap:.6em 1.25em}
#post .rate-nav{grid-template-columns:repeat(2,minmax(0,1fr));gap:0 1.15em;font-size:.86em}
}
@media(prefers-reduced-motion:reduce){#post .rate-sheet tbody tr{transition:none}}
)atlas"
R"atlas(
#post .pet-study :is(#estimate,#pulse,#gene,#shell,#chain,#catalog,#potential,#training){scroll-margin-top:6rem}
#post .pet-study .pulse-lead{display:flex;gap:1.25em;align-items:center;margin-block:1.7em .75em;border-block:1px solid var(--rule);padding:1em 0}
#post .pet-study .pulse-lead>div{min-width:0}
#post .pet-study .pulse-lead :is(h3,p,figure){margin:0}
#post .pet-study .pulse-lead figure{width:clamp(76px,13vw,124px);flex-shrink:0}
#post .pet-study .pulse-lead img{object-fit:contain;max-width:100%;height:auto}
#post .pet-study .pulse-form fieldset>div{grid-template-columns:repeat(3,minmax(0,1fr))}
#post .pet-study .pulse-totals{display:flex;align-items:center;gap:1em 3em;flex-wrap:wrap;margin:1em 0 1.35em;padding:.6em 0}
#post .pulse-totals dt{font-size:.84em;color:var(--efu-secondtext)}
#post .pulse-totals dd{font-size:1.45em;color:var(--accent-ink);margin:0;font-weight:670;line-height:1.45;font-variant-numeric:tabular-nums}
#post .pulse-totals small{font-size:.55em}
#post .pet-study .pulse-grid{contain:layout paint;overflow-x:auto;scrollbar-width:thin;max-width:100%;margin:.5em 0 1em}
#post .pet-study .pulse-grid:focus-visible{outline:2px solid var(--accent-ink);outline-offset:1px}
#post .pet-study .pulse-grid table{width:100%;border-collapse:collapse;margin:0;display:table;font-variant-numeric:tabular-nums}
#post .pet-study .pulse-grid :is(td,th){padding:.7em .6em;text-align:start;border:0;border-bottom:1px solid var(--rule);vertical-align:middle;font-size:.94em;line-height:1.55}
#post .pet-study .pulse-grid :is(tbody,td,th,tr){background:none}
#post .pet-study .pulse-grid tr:hover,#post .pet-study .pulse-grid tr.pulse-on{background:var(--wash);color:var(--accent-ink)}
#post .pet-study .pulse-grid tr.pulse-on th::before{content:"✦";font-size:.74em;margin-right:.45em;color:var(--accent-ink)}
#post .pet-study .pulse-grid tr>*:first-child{white-space:nowrap}
#post .pet-study .pulse-grid th{font-weight:620}
#post .pet-study .pulse-grid thead{color:var(--efu-secondtext)}
#post .pet-study :is(.pulse-path,.pulse-nodes){padding:0;list-style:none;display:flex;flex-wrap:wrap;gap:.48em 1.2em;align-items:center}
#post .pet-study :is(.pulse-path,.pulse-nodes) li{margin:0;padding:0}
#post .pet-study .pulse-path a{display:inline-flex;align-items:center;gap:.55em}
#post .pet-study .pulse-path small{display:block;color:var(--efu-secondtext)}
#post .pet-study .pulse-path li+li:before{content:"→";color:var(--efu-secondtext);margin-inline-end:.7em}
#post .pet-study .pulse-nodes{display:grid;grid-template-columns:repeat(7,minmax(0,1fr));gap:.4em 0;max-width:34em}
#post .pet-study .pulse-supply{display:inline-block;vertical-align:middle;line-height:1.8;margin:.16em .9em .16em 0}
#post .pet-study .pulse-supply a,#post .pet-study .pulse-supply img{display:inline;vertical-align:middle;margin:0}
#post .pet-study .pulse-supply img{width:28px;height:28px;object-fit:contain;margin-inline-end:.35em}
#post .pet-study .trial-jump{padding-block:.2em;border-block-end:1px dashed var(--rule);font-size:.92em}
#post .pet-study .trial-jump a:before{content:"↓";margin-inline-end:.35em;color:var(--accent-ink)}
#post .pet-study .gene-pets{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,8.4em),1fr));gap:.42em .75em;margin:.1em 0}
#post .pet-study .gene-pets a{display:flex;align-items:center;gap:.35em;line-height:1.35;border:0;min-height:46px}
#post .pet-study .gene-pets img{display:block;flex:none;object-fit:contain;margin:0}
#post .pet-study .gene-pets small{display:block;color:var(--efu-secondtext);font-size:.78em;font-weight:400}
#post .pet-study .gene-pets+details{margin:.35em 0 0;border:0}
#post .pet-study .gene-pets+details>summary{padding-block:.35em}
#post .pet-study .pulse-grid :is(th,td){word-break:normal;overflow-wrap:anywhere}
#post .pet-study .pulse-mark a{display:grid;place-items:center;min-width:2.5em;min-height:2.7em;position:relative;color:var(--efu-secondtext);font-variant-numeric:tabular-nums}
#post .pet-study .pulse-mark a::before{content:"";position:absolute;inset:auto auto 0 50%;width:5px;height:5px;border:1px solid currentColor;transform:translateX(-50%) rotate(45deg)}
#post .pet-study .pulse-mark.planned a{font-weight:700;color:var(--accent-ink)}
#post .pet-study .pulse-mark.planned a::before{background:currentColor}
#post .pet-study .pulse-mark.learned a{text-decoration:line-through}
#post .pet-study .gene-index a{display:inline-flex;align-items:center;gap:.38em}
#post .pet-study .gene-index img{object-fit:contain;flex:none;margin:0}
#post .pet-study .gene-index small{white-space:nowrap;opacity:.82}
#post .pet-study .atlas-facts{margin:0}
#post .pet-study .atlas-facts dd{overflow-wrap:anywhere}
#post .pet-study .pulse-detail{margin-block:.9em}
@media(max-width:760px){
  #post .pet-study .pulse-form fieldset>div{grid-template-columns:repeat(2,minmax(0,1fr));gap:.88em}
  #post .pet-study .pulse-form fieldset>div label:has(select[name=pet],select[name=gene],select[name=shell],select[name^=extra]){grid-column:1/-1}
  #post .pet-study .pulse-lead{align-items:start;gap:.65em}
  #post .pet-study .pulse-lead figure{width:66px}
  #post .pet-study .pulse-totals{gap:.7em 1.45em}
  #post .pet-study .pulse-totals dd{font-size:1.2em}
  #post .pet-study .pulse-grid :is(th,td){min-width:3.5em}
  #post .pet-study .pulse-grid :is(td,th):nth-child(n+2){min-width:5.25em}
  #post .pet-study .pulse-grid table:has(tr>*:nth-child(5)) td:nth-child(3){min-width:11em}
  #post .pet-study .pulse-nodes{gap:.22em 0}
  #post .pet-study .pulse-mark a{min-width:0;min-height:44px}
}
)atlas"
R"atlas(
#post .element-study :is(#mark,#actors,#pair,#versus){scroll-margin-top:6rem}
#post .element-study #versus{padding-top:1em}
#post .atlas .mark-compass{gap:.2em;justify-content:space-between;margin:1em 0}
#post .atlas .element-study :is(.mark-compass,.mark-matrix,.mark-types) :is(a,span){display:inline-flex;align-items:center;gap:.28em;white-space:nowrap}
#post .atlas .element-study .mark-compass a{padding:.5em;min-height:44px}
#post .atlas .element-study .element{display:inline-block;vertical-align:middle;width:22px;height:22px;margin:0;object-fit:contain}
#post .atlas .mark-heading{display:flex;gap:1.1em;align-items:center;margin:1.5em 0 .45em}
#post .atlas .mark-heading .element{width:64px;height:64px}
#post .atlas .mark-heading :is(h3,p){margin:0}
#post .atlas .mark-roles{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:1em 2.5em}
#post .atlas .mark-roles h4{margin:.94em 0 .5em}
#post .atlas .mark-roles p{margin:.5em 0}
#post .atlas .mark-gallery{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,8em),1fr));gap:.55em 1em}
#post .atlas .mark-gallery .teammate,#post .atlas .mark-linkup .teammate{display:flex;align-items:center;gap:.5em;line-height:1.32;border:0}
#post .atlas :is(.mark-gallery,.mark-linkup) img:not(.element){display:block;flex:none;object-fit:contain;width:44px;height:44px;margin:0}
#post .atlas .element-study .element-pair fieldset>div{grid-template-columns:repeat(2,minmax(0,1fr))}
#post .atlas .mark-linkup,#post .atlas .match-result{display:flex;gap:1.1em;align-items:center;flex-wrap:wrap}
#body-wrap #post .atlas form.match-form{display:block;margin:1em 0;padding:0;border:0;background:none;width:100%}
#post .match-form fieldset{min-width:0;border:0;border-top:1px solid var(--rule);padding:.4em 0;margin:0 0 .7em}
#post .match-form legend{font-weight:650;color:var(--accent-ink);padding-right:1em}
#post .match-form .mark-types{display:flex;flex-wrap:wrap;gap:.22em .85em;justify-content:space-between}
#post .match-form .mark-types label{display:flex;align-items:center;position:relative;gap:.24em;cursor:pointer;min-height:44px}
#body-wrap #post .atlas .match-form label input{display:block;opacity:1;visibility:visible;position:static;width:17px;height:17px;accent-color:var(--accent-ink);appearance:auto;margin:0;padding:0}
#post .match-form input:checked+span{font-weight:700;color:var(--accent-ink)}
#post .element-study .mark-matrix .pulse-grid th{min-width:4.5em}
#post .element-study .mark-matrix .pulse-grid :is(td,th){white-space:nowrap;text-align:center}
#post .element-study .mark-matrix .pulse-grid td{min-width:3.35em}
#post .element-study .mark-matrix .pulse-grid td.adv{color:var(--accent-ink);font-weight:700}
#post .element-study .mark-matrix .pulse-grid td.even{color:var(--efu-secondtext)}
#post .element-study .mark-matrix .pulse-grid td.weak{color:light-dark(#a44431,#ffa899)}
#body-wrap #post .element-study .mark-matrix .pulse-grid tr>*:first-child{position:sticky;left:0;background:var(--efu-card-bg,#fff);box-shadow:1px 0 0 var(--rule);z-index:3}
#body-wrap #post .element-study .mark-matrix .pulse-grid :is(th,td){white-space:nowrap;text-align:center;padding-inline:.48em}
#body-wrap #post .element-study .match-mode{display:flex;gap:1.4em;margin:.5em 0}
#body-wrap #post #versus .match-mode button{border:none;border-radius:0;box-shadow:none;border-bottom:2px solid transparent;background:transparent;color:inherit;font:inherit;cursor:pointer;min-height:44px;padding:0 .15em}
#body-wrap #post #versus .match-mode button:is(:hover,:focus-visible,[aria-pressed=true]),#body-wrap #post #elements :is(.mark-compass,#actors nav) [aria-current]{color:var(--accent-ink);border-bottom:2px solid currentColor;font-weight:670}
@media(max-width:700px){
  #post .atlas .mark-roles,#post .atlas .element-study .element-pair fieldset>div{grid-template-columns:minmax(0,1fr)}
  #post .atlas .mark-compass,#post .match-form .mark-types{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:.35em}
  #post .mark-roles .mark-gallery{grid-template-columns:repeat(2,minmax(0,1fr))}
  #post .element-study .mark-matrix .pulse-grid tr>*:first-child{min-width:4em}
}

)atlas"
R"atlas(
#post .agenda :is(section,#balance){scroll-margin-top:6rem}
#body-wrap #post #routine :is(.agenda-langs,.agenda-clock,.ink-settings:not([hidden])){display:flex;align-items:center;flex-wrap:wrap;gap:.5em 1.1em}
#body-wrap #post #routine .agenda-langs a{font-size:.9em;min-height:40px;display:inline-flex;align-items:center}
#body-wrap #post #routine .agenda-langs [aria-current]{border-bottom:2px solid currentColor;color:var(--accent-ink)}
#post #routine .agenda-clock time{font-size:1.8em;font-variant-numeric:tabular-nums;font-weight:650;line-height:1.2;color:var(--accent-ink);letter-spacing:-.03em}
#post .agenda .agenda-part{border:0;border-top:1px solid var(--rule);padding:.2em 0;margin:.5em 0}
#post .agenda .agenda-part summary{cursor:pointer;color:var(--accent-ink);font-weight:650;padding:.55em 0;min-height:44px}
#post .agenda .agenda-part>div{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:.8em 1.3em;padding-bottom:.5em}
#post .agenda .agenda-tide{background:linear-gradient(120deg,var(--wash),transparent 80%);padding:1em 1.3em;margin:1.4em 0;font-variant-numeric:tabular-nums}
#post .agenda .agenda-tide p{margin:.5em 0}
#post .agenda .agenda-tide h4{margin:0 0 .6em}
#post .agenda .agenda-tide strong{font-size:1.55em;color:var(--accent-ink);line-height:1.1}
#post .agenda :is(.agenda-columns,.agenda-pair){display:grid;grid-template-columns:1.1fr 1fr;gap:1.25em 2.3em;align-items:start}
#post .agenda .ink-settings label{display:inline-flex;align-items:center;gap:.55em}
#post .agenda .ink-settings select{padding:0 .65em;height:42px}
#post #routine .ink-settings[hidden],#post #routine button[hidden]{display:none}
#post .agenda .agenda-checks{min-width:0;display:flex;flex-direction:column;counter-reset:score finished;margin-bottom:.75em}
#post .agenda .agenda-checks h4{margin:1.45em 0 .4em;color:var(--accent-ink);order:-2}
#post .agenda .agenda-row{display:flex;flex-wrap:wrap;align-items:center;gap:.1em .65em;border-bottom:1px dashed var(--rule);line-height:1.65;min-height:48px;padding-block:.3em}
#post .agenda .agenda-row>label{display:flex;align-items:center;gap:.65em;flex:1 1 11em;font-size:.945em;min-height:40px;cursor:pointer;min-width:0}
#post .agenda .agenda-row>label>span{min-width:0;overflow-wrap:anywhere}
#body-wrap #post #routine .agenda-row a{margin-left:auto;min-height:38px;display:inline-flex;align-items:center;color:var(--accent-ink);font-size:.86em}
#post .agenda .agenda-row>b{font-size:.89em;color:var(--accent-ink);font-variant-numeric:tabular-nums}
#body-wrap #post #routine input[type=checkbox]{display:inline-block;appearance:auto;position:static;opacity:1;clip-path:none;visibility:visible;accent-color:var(--accent-ink);cursor:pointer;margin:0;flex:none;width:18px;height:18px}
#post .agenda .agenda-row:has(input:checked){counter-increment:score var(--score) finished 1}
#post .agenda .agenda-row input:checked+span,#post .agenda .agenda-note label:has(input:checked)+input{color:var(--efu-secondtext);text-decoration:line-through}
#post .agenda .agenda-row:has(:focus-visible){outline:1px solid var(--accent-ink);outline-offset:2px}
#post #routine .agenda-readout{order:-1;align-self:stretch;display:flex;align-items:center;flex-wrap:wrap;gap:.4em;min-height:44px;position:sticky;top:4rem;background:var(--efu-card-bg);border-block:1px solid var(--rule);font-size:.9em;font-variant-numeric:tabular-nums;z-index:3}
#post .agenda .agenda-done::after{content:counter(finished)}
#post .agenda .agenda-sum::after{content:counter(score)}
#body-wrap #post #routine [data-uncheck]{font:inherit;color:var(--accent-ink);padding:0 .3em;border:0;background:none;min-height:40px;margin-left:auto}
#post .agenda .agenda-note{display:flex;align-items:center;gap:.35em;margin:.6em 0}
#post .agenda .agenda-note label{display:grid;place-items:center;min-width:44px;min-height:44px;cursor:pointer}
#body-wrap #post #routine .agenda-note label>input[type=checkbox]{width:20px;height:20px;min-height:20px;margin:0}
#post .agenda .agenda-note input[type=text]{flex:auto;min-width:0;background:var(--wash);color:inherit;border:1px solid var(--rule);padding:.55em .8em;font-size:16px}
#post #routine #supplies .pulse-grid td{min-width:5.5em}
#post #routine #supplies .pulse-grid th{white-space:normal}
#post #routine #supplies .pulse-grid td:nth-child(2){min-width:min(17em,56vw)}
#post #routine #supplies .pulse-grid td:last-child{min-width:7em}
#post #routine #supplies .pulse-grid tr:has(td:nth-child(6)) td:nth-child(3){min-width:4em}
@media(max-width:820px){
#post .agenda .agenda-columns{grid-template-columns:minmax(0,1fr);gap:0}
#post .agenda .agenda-part>div{grid-template-columns:repeat(2,minmax(0,1fr));gap:.6em .9em}
#post #routine .agenda-readout{top:3.45rem}
#post #routine .agenda-clock{font-size:.935em}
#post #routine .agenda-tide{padding:.85em}
}
@media(prefers-reduced-motion:no-preference){
#post #routine .agenda-row{transition:background .24s var(--ease)}
#post #routine .agenda-row:is(:focus-within,:hover){background:var(--wash)}
#post #routine .agenda-row input:checked+span{animation:dagger-check .32s var(--ease)}
@keyframes dagger-check{from{transform:translateX(-.25em);opacity:.58}to{transform:none;opacity:1}}
}
)atlas"
R"atlas(
#body-wrap #post #routine form.agenda-checks{display:flex;position:relative;max-width:100%;min-width:0;width:100%;flex-direction:column;align-items:stretch;gap:0;padding:0;margin:0 0 .6em;border:0;background:none}
#body-wrap #post #routine .agenda-checks label{display:flex;cursor:pointer}
#post #routine .agenda-dungeons td small{display:none}
#post #routine .agenda-dungeons td:last-child a{display:inline-flex;align-items:center;min-height:44px}
#body-wrap #post #routine .agenda-checks:not(:has(input:checked)) [data-uncheck]{visibility:hidden}
@media(max-width:760px){
#body-wrap #post #routine .agenda-dungeons :is(table,tbody){display:block;max-width:100%;width:100%;overflow:visible}
#body-wrap #post #routine .agenda-dungeons thead{position:absolute;clip-path:inset(100%);width:1px;height:1px;overflow:hidden}
#body-wrap #post #routine .agenda-dungeons tr{display:grid;grid-template-columns:1fr auto;align-items:center;border-top:1px solid var(--rule);padding:.6em 0;row-gap:.4em}
#body-wrap #post #routine .agenda-dungeons tr :is(td,th){min-width:0;display:block;white-space:normal;overflow-wrap:anywhere;padding:0;border:none;font-size:.94em;line-height:1.65}
#body-wrap #post #routine .agenda-dungeons tr td{grid-column:1/-1}
#body-wrap #post #routine .agenda-dungeons tr th{grid-column:1;font-weight:700}
#body-wrap #post #routine .agenda-dungeons td small{display:inline;color:var(--efu-secondtext);margin-right:.55em}
#body-wrap #post #routine .agenda-dungeons tr td:last-child{grid-row:1;grid-column:2;font-weight:700}
#body-wrap #post #routine .agenda-dungeons .pulse-grid{overflow:visible}
}
)atlas"
R"atlas(
#post #staff{font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
#post #staff section{padding-block:1em 1.5em;border-top:1px solid var(--rule);scroll-margin-block-start:5em}
#post #staff .posting-head,#staff .post-tier,#staff .post-assigned,#staff .worker-row,#staff .post-match h4{display:flex;align-items:center;justify-content:space-between;gap:.65em}
#post #staff h3,#post #staff .posting-head h2,#post #staff .post-match h4{margin:0 0 .5em;padding:0}
#staff .posting-head img{width:min(22%,100px);height:auto;object-fit:contain}
#post #staff .post-count b{font-size:1.9em;font-weight:600;color:var(--accent-ink)}
#staff .post-tier{border-bottom:1px solid var(--rule);color:var(--accent-ink)}
#staff .post-pairs,#staff .post-hiring,#staff .worker-marks>div{display:grid;gap:.75em 1.4em;grid-template-columns:repeat(auto-fit,minmax(min(100%,17em),1fr))}
#staff .post-hiring{grid-template-columns:repeat(auto-fit,minmax(min(100%,10em),1fr));margin:1em 0}
#staff .post-hiring>div{display:grid;align-content:start;border-top:1px solid var(--rule);padding-top:.5em}
#staff .post-hiring a{padding:.35em 0}#staff .post-hiring a+a{color:var(--efu-secondtext);font-size:.88em}
#staff .post-match{min-width:0;padding-block:.5em}
#staff .post-assigned,#staff .worker-row{min-height:3.65em;padding:.4em .15em;border-bottom:1px dashed var(--rule)}
#staff .post-assigned>span:last-child{text-align:end;display:grid;flex-shrink:0}
#staff .post-assigned:hover,#staff .worker-row:focus-within{background:var(--wash)}
#staff .post-who,#staff .post-who a{display:inline-flex;align-items:center;gap:.6em;min-width:0}
#staff .post-who small{white-space:nowrap}
#post #staff .post-who img{width:2.6em;height:2.6em;object-fit:contain;margin:0;flex-shrink:0;transition:transform .3s var(--ease)}
@media (hover:hover) and (prefers-reduced-motion:no-preference){#staff .post-assigned:hover .post-who img{transform:translateY(-3px) rotate(-4deg)}}
#staff .worker-row strong{font-size:.92em;color:var(--accent-ink);padding-inline-start:.7em}
#post #staff .worker-row p{margin:.25em 0}
#staff .worker-marks>div{grid-template-columns:repeat(auto-fit,minmax(min(100%,8em),1fr));padding-block:.75em}
#post #staff .post-line>div,#post #staff .post-level,#post #staff .worker-choice{display:grid;grid-template-columns:1.45fr 1fr 1.25fr;align-items:end;gap:.6em}
#post #staff .post-level{grid-template-columns:1fr 2fr;align-items:center}
#post #staff .worker-choice{grid-template-columns:2fr 1fr}
#body-wrap #post #staff .post-form button{min-height:44px;min-width:0;width:fit-content;max-width:100%;font-size:.95em;white-space:normal;line-height:1.5;padding:.65em 1.4em;margin-block:.8em;flex-shrink:0}
#body-wrap #post #staff .worker-row button{color:var(--accent-ink);background:none;padding:.5em;box-shadow:none;margin:0}
#body-wrap #post #staff summary{padding:.75em 0;cursor:pointer;color:var(--accent-ink)}
#body-wrap #post #staff :is(select,input,textarea){width:100%;min-width:0;min-height:44px;box-sizing:border-box;font:inherit;font-size:16px}
#post #staff textarea{line-height:1.6;background:var(--efu-card-bg);color:inherit;border:1px solid var(--rule);resize:vertical;padding:.8em;border-radius:.6em}
@media(max-width:580px){#post #staff .post-line>div{gap:.4em;grid-template-columns:1.15fr .9fr 1.15fr}#body-wrap #post #staff :is(select,input){padding-inline:.35em}#post #staff .worker-marks>div{grid-template-columns:1fr 1fr}#post #staff .post-hiring{grid-template-columns:1fr 1fr}#staff .post-who,#staff .post-who a{gap:.35em}#staff .post-assigned{font-size:.94em}}
)atlas"
R"atlas(
#post #iv :is(section,article,h3){scroll-margin-top:5.5rem}
#post #iv{font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
#post #iv .iv-form .iv-pet,#post #iv .iv-form .iv-values,#post #iv .iv-values>div{display:grid;align-items:end;grid-template-columns:minmax(0,2fr) 1fr 1fr;gap:.65em 1em}
#post #iv .iv-form .iv-values{grid-template-columns:repeat(auto-fit,minmax(min(100%,14em),1fr))}
#post #iv .iv-values>div{grid-template-columns:1.4fr 1fr;gap:.5em}
#body-wrap #post #iv .iv-form :is(select,input){min-width:0;max-width:100%;width:100%;min-height:44px;font-size:16px;box-sizing:border-box}
#post #iv .iv-form .iv-actions{display:flex;align-items:end;flex-wrap:wrap;gap:.5em 1em}
#body-wrap #post #iv .iv-actions button{margin:0;min-height:44px;width:auto}
#post #iv .iv-tracks,#post #iv .iv-matches{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,15em),1fr));gap:1.1em 1.45em}
#post #iv .iv-tracks{grid-template-columns:repeat(auto-fit,minmax(min(100%,18em),1fr))}
#iv .iv-matches a.iv-reading{display:grid;grid-template-columns:1fr auto;align-items:center;gap:.3em;border-bottom:1px dotted var(--rule);padding:.55em 0}
#iv .iv-reading strong{font-weight:650;font-size:1.15em}
#iv .iv-reading small{grid-column:1/-1;color:var(--efu-secondtext)}
#post #iv .iv-track{border-top:1px solid var(--rule);padding-block-start:.7em}
#post #iv .iv-track h4{margin:0 0 .6em;font-size:1.05em}
#post #iv .iv-track ol{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));list-style:none;margin:0;padding:0;gap:.75em 1.1em}
#post #iv .iv-track li{display:flex;flex-direction:column;gap:.2em;align-items:flex-start;min-width:0;padding:0;margin:0;line-height:1.35}
#post #iv .iv-track li:before{display:none}
#iv .iv-track li span{font-size:.78em;letter-spacing:.08em;color:var(--efu-secondtext)}
#post #iv .iv-track li.iv-at :is(b,span){color:var(--accent-ink);font-weight:750}
#post #iv .iv-track p{display:flex;justify-content:space-between;gap:1em;margin:.7em 0 0;padding:.55em 0;border-top:1px dashed var(--rule);color:var(--accent-ink)}
#post #iv .iv-conflict{border-inline-start:2px solid var(--accent-ink);padding-inline-start:1em}
@media(max-width:600px){#post #iv .iv-form .iv-pet{grid-template-columns:1fr 1fr}#post #iv .iv-pet label:first-child{grid-column:1/-1}#post #iv .iv-track ol{gap:.8em .45em}#post #iv .iv-form .iv-actions>*{flex:1 1 10em}#body-wrap #post #iv .iv-form :is(select,input){padding-inline:.45em}}
@media(prefers-reduced-motion:no-preference){#post #iv .iv-track:target ol{animation:gradeRead .52s var(--ease)}@keyframes gradeRead{from{opacity:.45;transform:translateY(5px)}}}
)atlas"
R"atlas(
#post .iv-evidence{margin-block:0 .65em;padding:.75em 0;border-block-end:1px solid var(--rule);line-height:1.65;font-variant-numeric:tabular-nums}
#post .iv-evidence p{margin:.28em 0;overflow-wrap:anywhere}
#post .iv-evidence strong,#post .fact-result{color:var(--accent-ink);font-weight:640}
#post .iv-evidence .iv-proof{font-size:.92em}
#post .iv-evidence p>span{display:inline-block;font-size:.88em}
@media(max-width:540px){#post #judge .pulse-lead{display:grid;grid-template-columns:52px minmax(0,1fr);gap:.25em .65em;padding-block:.55em;margin-bottom:0}#post #judge .pulse-lead>div{display:contents}#post #judge .pulse-lead h3{margin:0;align-self:center}#post #judge .pulse-lead figure{width:52px;margin:0}#post #judge .pulse-lead .atlas-links{grid-column:1/-1;gap:.35em .9em;margin:.18em 0}#post #judge .pulse-lead .atlas-links a{min-height:34px}#post .iv-evidence{padding:.5em 0}#post .iv-evidence p{font-size:.91em}}
#post .iv-baseline{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(95px,100%),1fr));gap:.85em .45em;margin:1em 0}
#post .iv-baseline div{min-width:0;padding-block:.3em}
#post .iv-baseline dt{color:var(--efu-secondtext);font-size:.86em}
#post .iv-baseline dd{margin:0;font-size:1.12em;font-weight:640;letter-spacing:.02em;font-variant-numeric:tabular-nums}
#post .base-codex summary{overflow-wrap:anywhere}
#post .source-facts .fact-result{font-weight:580;font-size:.83em;margin-inline:.65em}
#post .source-facts .fact-result.other{color:var(--efu-secondtext)}
@media(prefers-reduced-motion:no-preference){#post .base-codex[open] .iv-baseline>div{animation:gradeRead .44s var(--ease) both}#post .base-codex[open] .iv-baseline>div:nth-child(even){animation-delay:.06s}#post .base-codex[open] .iv-baseline>div:nth-child(3n){animation-delay:.12s}}
)atlas"
R"atlas(
#post .history-quick{display:flex;align-items:baseline;flex-wrap:wrap;gap:.4em 1em;margin:1em 0 1.6em;padding:.7em 0;border-block:1px solid color-mix(in srgb,currentColor 12%,transparent);line-height:1.75}
#post .history-quick small{flex:1 1 24em;color:var(--efu-secondtext)}
#post .history-quick a{font-weight:600;white-space:normal;overflow-wrap:anywhere}
#post .source-kicker .historical-note,#post .historical-note{font-weight:550;color:var(--efu-secondtext);font-size:.94em;letter-spacing:.045em}
#post .history-results{margin-block:1.5em}
#post .iv-audit h4{margin:.9em 0 .35em}
#post .iv-audit .atlas-links{gap:.4em .8em;max-height:26em;overflow:auto;scrollbar-width:thin;padding:.2em}
#post .iv-audit .atlas-links a{overflow-wrap:anywhere}
#post .iv-audit>summary{white-space:normal;line-height:1.8;overflow-wrap:anywhere}
@media(prefers-reduced-motion:no-preference){#post .iv-audit[open]>:not(summary),#post .history-quick a{animation:gradeRead .38s var(--ease) both}}
)atlas"
R"atlas(
#post #shelves{scroll-margin-top:86px;margin:1.5em 0}
#post .shelf-books{border-block:1px solid color-mix(in srgb,currentColor 14%,transparent)}
#post .shelf-books summary{cursor:pointer;line-height:1.55;padding:.86em 0;font-weight:650}
#post .shelf-books nav{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,10em),1fr));gap:.18em 1.2em;padding:.1em 0 .9em}
#post .shelf-books nav>a{display:flex;align-items:center;justify-content:space-between;padding:.5em .32em;min-height:42px;border-bottom:1px dashed color-mix(in srgb,currentColor 14%,transparent)}
#post .shelf-books small{color:var(--efu-secondtext);font:500 .87em/1.4 var(--efu-font-family,inherit);font-variant-numeric:tabular-nums}
#post .shelf-children{display:flex;align-items:baseline;flex-wrap:wrap;gap:0 1.15em;font-size:.9em;margin-block:.96em}
#post .shelf-children>a{padding:.4em 0;min-height:40px}
#post :is(.shelf-books,.shelf-children) a[aria-current]{color:var(--efu-main);text-decoration:underline;text-underline-offset:.42em}
#post .shelf-current,#post .shelf-search{display:flex;align-items:center;justify-content:space-between;gap:1em;margin:1em 0}
#post .shelf-current>strong{font-size:1.24em}
#post .shelf-search input{flex:1;min-width:0;max-width:100%;height:43px;border:0;color:inherit;background:transparent;font:inherit;border-bottom:1px solid color-mix(in srgb,currentColor 25%,transparent)}
#post .shelf-search button{padding:.56em 1.2em;min-height:42px;background:var(--efu-main);border:0;border-radius:1.7em;color:var(--efu-white,#fff);font-weight:650}
#post .source-kicker :is(.historical-note,.shelf-subject){display:block;line-height:1.5;font-size:.85em;font-weight:500;margin-top:.2em;color:var(--efu-secondtext)}
#post .source-by>.shelf-summary{display:block;flex-basis:100%;font-size:1.045em;font-weight:500;color:var(--efu-fontcolor);line-height:1.65;margin-block:.17em .33em}
#post .shelf-actions{margin-block:.6em 1.1em}
#post .source-cover img[width="480"]{width:min(100%,480px);height:auto;max-width:100%;max-height:380px;object-fit:contain}
@media (max-width:700px){#post .shelf-books nav{grid-template-columns:repeat(2,minmax(0,1fr));gap:.3em 1em}#post .source-kicker{flex-wrap:wrap;row-gap:0}#post .shelf-children{gap:.2em 1em}#post .shelf-search{gap:.6em}}
@media (prefers-reduced-motion:no-preference){#post .shelf-books nav>a{transition:padding .24s,background .24s}#post .shelf-books nav>a:is(:focus-visible,:hover){padding-inline:.65em;background:linear-gradient(115deg,color-mix(in srgb,var(--efu-main) 10%,transparent),transparent)}#post .shelf-books[open] nav{animation:shelf-open .28s ease-out both}@keyframes shelf-open{from{opacity:.5;transform:translateY(-4px)}}}
)atlas"
R"atlas(
#post .order-compare{margin-block:1.25em}
#post .order-compare ol{margin:1em 0;padding:0;list-style:none}
#post .order-compare li{display:grid;grid-template-columns:minmax(0,1fr) auto minmax(5em,auto);align-items:center;gap:.4em 1.2em;margin:0;padding:.85em .5em;border-bottom:1px dashed color-mix(in srgb,currentColor 17%,transparent);font-variant-numeric:tabular-nums;line-height:1.55}
#post .order-compare li:before{display:none}
#post .order-compare li>strong{text-align:right;font-size:1.12em}
#post .order-compare li>span,#post .order-compare li small{display:block;color:var(--efu-secondtext);font-size:.9em}
#post .order-compare li[aria-current]{background:linear-gradient(110deg,color-mix(in srgb,var(--efu-main) 8%,transparent),transparent);color:var(--efu-main)}
#post .shelf-steps>a{display:inline-grid;place-items:center;min-width:42px;min-height:42px;font-variant-numeric:tabular-nums}
#post .shelf-steps>a[aria-current]{color:var(--efu-main);box-shadow:inset 0 -2px}
#post .shelf-instruction{max-width:38em;line-height:1.92}
@media(max-width:570px){#post .order-compare li{grid-template-columns:1fr auto}#post .order-compare li>div{grid-column:1/-1}#post .order-compare li>small{font-size:.86em}}
)atlas"
R"atlas(
.daily-quotes{margin:1.25rem 0;padding:1.1rem .15rem;border-block:1px solid color-mix(in srgb,currentColor 18%,transparent);scroll-margin-top:6rem}.daily-quotes header{display:flex;align-items:baseline;gap:.4rem 1.5rem;justify-content:space-between;flex-wrap:wrap}.daily-quotes header h3{margin:0}.daily-quotes time{font-size:.9rem;font-variant-numeric:tabular-nums;opacity:.8}.daily-quotes>div{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,16rem),1fr));gap:1.15rem;margin:1.1rem 0}.daily-quotes>div section{display:grid;justify-items:start;gap:.25rem;min-width:0;background:linear-gradient(101deg,color-mix(in srgb,#399086 10%,transparent),transparent);padding:.85rem 1rem;border-inline-start:2px solid #498c80}.daily-quotes>div section+section{background:linear-gradient(101deg,color-mix(in srgb,#c58e4b 10%,transparent),transparent);border-color:#bd955b}.daily-quotes strong{font-size:1.18rem;overflow-wrap:anywhere}.daily-quotes section a{display:inline-flex;align-items:center;min-height:42px}.daily-quotes p{margin:.6rem 0}.market-desk .local-price{margin:0 0 1rem}.local-price summary{cursor:pointer;padding:.65rem 0;font-weight:600}.market-desk .local-price>div{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,12rem),1fr));gap:.8rem;margin:.6rem 0 1rem}.local-price input{box-sizing:border-box;width:100%}.local-price input:placeholder-shown{font-weight:400}.market-desk .local-price label{display:grid;grid-template-rows:1fr auto;gap:.4rem}.market-desk .local-price button{min-height:42px}
)atlas"
R"atlas(
#shops{container:shops/inline-size;font-variant-numeric:tabular-nums;--ink-soft:color-mix(in srgb,var(--efu-main) 6%,transparent)}
#shops :is([id],.shop-group){scroll-margin-top:84px}
#shops .shop-tabs{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:.6rem;border-block:1px solid var(--rule);margin:.8rem 0}
#shops .shop-tabs a{display:grid;align-content:start;gap:.28rem;position:relative;min-width:0;padding:.8rem;line-height:1.6;color:inherit;transition:background .23s}
#shops .shop-tabs a:is(:hover,:focus-visible,[aria-current]){background:linear-gradient(128deg,var(--ink-soft),transparent)}
#shops .shop-tabs a[aria-current]::after{content:"";position:absolute;bottom:-1px;inset-inline:0;height:2px;background:var(--efu-main)}
#shops .shop-tabs a span{font-weight:650}
#shops .shop-tabs b{font-size:1.45em;font-weight:600;color:var(--efu-main);margin-left:.3rem}
#shops .shop-tabs small,#shops .shop-id small,#shops .shop-day small{font-size:.85em;color:var(--efu-secondtext);display:block}
#shops .ink-settings:not([hidden]),#shops .shop-day header,#shops .shop-group :is(header,footer){display:flex;flex-wrap:wrap;align-items:center;gap:.38em 1.3em;justify-content:space-between}
#shops .ink-settings[hidden]{display:none}
#shops :is(.ink-settings label,.shop-checks label,.shop-focus){display:inline-flex;align-items:center;min-height:44px;cursor:pointer;font-size:.92em;gap:.45em}
#shops input[type=checkbox]{margin:0;width:1.08rem;height:1.08rem;accent-color:var(--efu-main);flex:none}
#shops .ink-settings select{width:4rem;min-height:40px}
#shops .shop-group,#shops .shop-day,#shops .shop-line{padding-block:1.2rem .6rem;border-top:1px solid var(--rule);margin:1.1rem 0 .6rem}
#shops :is(.shop-group,.shop-day) h4{margin:0;line-height:1.6;font-size:1.06rem}
#shops .shop-group footer{color:var(--efu-secondtext);font-size:.9em}
#shops .shop-group footer button{min-height:44px;background:none;color:var(--efu-main);border:none;cursor:pointer}
#shops .shop-group ul,#shops .shop-day ul{list-style:none;padding:0;margin:.48rem 0}
#shops :is(.shop-group,.shop-day) li{margin:0;min-width:0;display:grid;align-items:center;gap:.45rem 1.1rem;grid-template-columns:minmax(11rem,1.2fr) minmax(9.2rem,.9fr) auto auto;border-bottom:1px dashed var(--rule);padding:.66rem 0;line-height:1.62;transition:background .22s}
#shops :is(.shop-group,.shop-day) li:is(:target,:hover,:focus-within){background:var(--ink-soft)}
#shops .shop-day li{grid-template-columns:minmax(0,1fr) minmax(0,1fr)}
#shops li::before{display:none}
#shops li a{display:inline-flex;min-height:43px;align-items:center;overflow-wrap:anywhere}
#shops .shop-id{display:flex;align-items:center;gap:.6rem;min-width:0}
#shops .shop-id img{width:48px;height:48px;object-fit:contain;flex-shrink:0;transition:transform .3s ease}
#shops .shop-id a{font-weight:600}
#shops li:is(:focus-within,:hover) .shop-id img{transform:translateY(-3px) rotate(-3deg)}
#shops .shop-cost{display:flex;flex-direction:column;font-size:.96em;overflow-wrap:anywhere}
#shops .shop-cost b{font-size:.89em;color:var(--efu-secondtext);font-weight:500}
#shops .shop-checks{display:inline-flex;flex-wrap:wrap;align-items:center;gap:.7rem}
#shops .shop-checks label:has(:checked){color:var(--efu-main);font-weight:650}
#shops .shop-sr{position:absolute;clip-path:inset(100%);width:1px;height:1px;overflow:hidden}
#shops .shop-line div[role=status]{padding:.8rem 1rem;line-height:1.6;border-inline-start:2px solid #488e81;background:linear-gradient(100deg,var(--ink-soft),transparent)}
#shops .shop-line div[role=status] p{margin:.3em 0}
#shops .shop-line :is(label,.atlas-links){min-width:0}
#shops .shop-group header span{color:var(--efu-secondtext)}
#shops input:focus-visible{outline:2px solid var(--efu-main);outline-offset:3px}
#shops .shop-line div[role=status] strong{font-size:1.3em}
#shops .shop-warning{padding:.35em 0 .35em 1rem;border-inline-start:2px solid #c58e4b}
#shops .shop-focus:has(:checked)~.shop-group li:has(input:checked){display:none}
@container shops (max-width:47rem){
#shops .shop-group li{grid-template-columns:minmax(0,1.45fr) minmax(0,1fr);gap:.25rem .6rem}
#shops .shop-group li>a,#shops .shop-cost{justify-self:end;text-align:end}
#shops .shop-checks{gap:.6rem}
#shops .shop-id img{width:39px;height:39px}
}
@container shops (max-width:31rem){
#shops .shop-tabs{gap:.08rem}
#shops .shop-tabs a{padding:.5rem .19rem;font-size:.87em;line-height:1.5}
#shops .shop-tabs a small{overflow-wrap:anywhere;font-size:.83em;text-wrap:balance}
#shops .shop-tabs b{font-size:1.2em;margin:0}
#shops .shop-group li{font-size:.94em}
#shops .shop-id{gap:.3rem;align-items:start}
#shops .shop-id img{width:33px;height:33px}
#shops .shop-cost{font-size:.89em}
#shops .shop-id small{line-height:1.6}
}
@media (prefers-reduced-motion:reduce){#shops li:is(:focus-within,:hover) .shop-id img{transform:none}}
)atlas"
R"atlas(
/* A market order stays legible beside the home journal at any width. */
#post .market-desk :is(#plan,#joint,#board,#stockroom,[id^="item-"]){scroll-margin-top:6rem}
#post .market-desk :is(#plan,#joint,#board,#stockroom,fieldset){min-width:0}
#post .trade-nav{position:relative;gap:.35em 1.1em;border-bottom:1px solid var(--rule);margin:.6em 0 1.7em}
#post .trade-nav a{min-height:44px;align-content:center;position:relative}
#post .trade-nav a[aria-current]::after{content:"";position:absolute;inset:auto 0 -1px;background:var(--efu-main);height:2px}
#post .market-desk :is(.joint-options,.joint-details ul){display:grid;gap:.5rem 1rem;grid-template-columns:repeat(auto-fit,minmax(min(100%,12rem),1fr))}
#post #joint #stockroom fieldset{border:0;border-top:1px solid var(--rule);margin:1.4rem 0;padding:1rem 0 0}
#post #joint #stockroom legend{font-weight:650;color:var(--accent-ink);padding:0 .8rem 0 0}
#post #stockroom .joint-options label{display:grid;align-content:end;gap:.34em;font-weight:600;font-size:.91em;min-width:0}
#stockroom .joint-options :is(input,select),#stockroom .stock-bin input{margin:0;height:44px;width:100%;min-width:0;font-size:16px;box-sizing:border-box}
#stockroom .stock-bin input{text-align:right;font-variant-numeric:tabular-nums;padding-inline:.5em}
#stockroom .stock-bin input:placeholder-shown:not(:focus){background:transparent}
#stockroom .stock-bin input::placeholder{opacity:.7;color:inherit}
#stockroom .stock-bin input:not(:placeholder-shown){border-color:var(--efu-main)}
#post .market-desk :is(.market-lines,.joint-details,.stock-bin){padding:0;border:0;border-block-end:1px solid var(--rule);border-radius:0;background:transparent;min-width:0;margin:0}
#post .market-desk :is(.market-lines,.joint-details,.stock-bin) summary{cursor:pointer;color:var(--accent-ink);padding:.66em 0;min-height:46px;line-height:1.55;font-weight:620}
#post .market-desk .stock-bin summary small{font-weight:450;margin-left:.6em;color:var(--efu-secondtext)}
.stock-grid>div{display:grid;grid-template-columns:minmax(0,1fr) repeat(2,minmax(0,min(26%,10rem)));gap:.45em;align-items:center;min-height:3.1em;border-top:1px dashed var(--rule);line-height:1.4}
.stock-grid small{display:block;font-size:.77em;color:var(--efu-secondtext);line-height:1.6}
.stock-grid b:not(:first-child){text-align:right}
.stock-grid>div:is(:hover,:focus-within,.chosen-stock),.market-lines li:is(:focus-within,:hover,.focused){background:var(--wash)}
#post .joint-submit{position:sticky;bottom:1rem;background:color-mix(in srgb,var(--efu-card-bg,#fff) 96%,transparent);border-top:1px solid var(--rule);z-index:3;display:flex;flex-wrap:wrap;gap:.4em 1.2em;padding:.75em 0;align-items:center}
#post #plan .joint-score{margin:1.1em 0 1.3em;padding:1.3rem .2rem;border-block:1px solid var(--rule);background:linear-gradient(105deg,var(--wash),transparent 80%)}
#post #plan .joint-score strong{display:block;color:var(--accent-ink);font-size:clamp(1.7em,5vw,2.65em);font-variant-numeric:tabular-nums;line-height:1.4;letter-spacing:-.035em}
#post #plan .joint-score p{margin:0}
#body-wrap #post #plan .joint-compare button{width:100%;display:grid;min-width:0;box-shadow:none;filter:none;grid-template-columns:minmax(0,1fr) repeat(3,minmax(0,1.2fr));align-items:center;gap:.28rem .8rem;min-height:3.5rem;line-height:1.35;padding:.75em .5em;background:transparent;color:inherit;border-radius:0;border:0;border-top:1px dashed var(--rule);text-align:right;font:inherit;cursor:pointer}
#body-wrap #post #plan .joint-compare button>span:first-child{text-align:left}
#body-wrap #post #plan .joint-compare button:is(:hover,:focus-visible,[aria-pressed=true]){background:var(--wash);color:var(--accent-ink)}
#body-wrap #post #plan .joint-compare button[aria-pressed=true] span:first-child:before{content:"✓ ";font-weight:700}
#post .joint-receipt>div,#body-wrap #post .market-desk .market-lines li{display:grid;align-items:baseline;grid-template-columns:minmax(0,1.3fr) minmax(0,1.2fr) minmax(0,1fr);line-height:1.5;gap:.32rem 1rem;padding:.66em 0;font-variant-numeric:tabular-nums}
#post .joint-receipt>div:nth-child(odd){background:var(--wash)}
#post .market-desk :is(.joint-receipt,.market-lines) :is(small,b,li span){text-align:right}
#post .board-brief,#post .market-key,#post .market-plane output:not([hidden]){display:flex;flex-wrap:wrap;gap:.15em 1.35em;align-items:baseline;line-height:1.65}
#post .board-brief b{font-variant-numeric:tabular-nums;font-size:1.32em;color:var(--accent-ink)}
#board [data-family]{--dye:#5f86b7}
#board [data-family="1"]{--dye:#238477}
#board [data-family="2"]{--dye:#d18432}
#board [data-family="3"]{--dye:#5e70b9}
#board [data-family="4"]{--dye:#af5489}
#post .market-key{font-size:.91em}
.market-key span::before{content:"";display:inline-block;width:.59em;height:.59em;transform:rotate(45deg);background:var(--dye);margin-right:.65em}
#post .market-plane canvas:not([hidden]){cursor:crosshair;display:block;touch-action:pan-y;width:100%;height:clamp(17rem,36vw,24rem);margin-top:.9em;background:radial-gradient(ellipse at 48% 75%,var(--wash),transparent 71%)}
#post .market-plane output:not([hidden]){min-height:3.6em;align-content:center;border-block:1px solid var(--rule);margin-bottom:.8em;padding:.5em 0}
#post .market-plane output a{font-weight:650}
@media(max-width:760px){
 #post .joint-submit{bottom:4.6rem}
 #post #joint #stockroom .joint-options{grid-template-columns:repeat(2,minmax(0,1fr));column-gap:.65rem}
 #body-wrap #post #plan .joint-compare button{grid-template-columns:repeat(2,minmax(0,1fr));font-size:.94em}
 #body-wrap #post #plan .joint-compare button span:last-of-type{text-align:left}
 #post .joint-receipt>div,#body-wrap #post .market-desk .market-lines li{grid-template-columns:minmax(0,1fr) minmax(0,1.3fr);font-size:.93em}
 #post .market-desk :is(.joint-receipt,.market-lines) small{grid-column:1/-1}
 #post .market-desk #stockroom fieldset{padding-inline:0}
 #post .stock-grid>div{font-size:.91em;padding:.25em 0;gap:.25em;grid-template-columns:minmax(0,1fr) repeat(2,minmax(0,27%))}
 .stock-grid>div>span{overflow-wrap:anywhere}
 #stockroom .stock-bin input{appearance:textfield;padding-inline:.15rem}
 #stockroom .stock-bin input::-webkit-inner-spin-button{appearance:none}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post #plan .joint-compare button,#post .market-lines li,#post .stock-grid>div{transition:background .23s,color .23s}
 #post .market-desk :is(.stock-bin,.joint-details)[open]>*:not(summary){animation:bin-shift .36s cubic-bezier(.2,.73,.23,1)}
 @keyframes bin-shift{from{opacity:.25;transform:translateY(-.48em)}}
}
)atlas"
R"atlas(
#post #stockroom .bin-search:not([hidden]){position:sticky;top:4.15rem;z-index:4;display:flex;gap:.7em;align-items:end;background:var(--efu-card-bg);padding:.5rem 0;border-bottom:1px solid var(--rule)}
#post #stockroom .bin-search label:first-child{min-width:0;flex:1;display:grid;font-size:.88em;font-weight:600;gap:.35rem}
#post #stockroom .bin-search input[type=search]{height:44px;font-size:16px;width:100%;min-width:0;box-sizing:border-box}
#post #stockroom .bin-search input[type=checkbox]{padding:0;margin:0;min-height:1.1em;width:1.1em;height:1.1em;accent-color:var(--efu-main)}
#post #stockroom .bin-search label:nth-child(2),#post #stockroom .bin-search output{min-height:44px;display:flex;align-items:center;gap:.33em;font-size:.9em}
#post #stockroom .bin-search output{color:var(--efu-secondtext)}
#post #stockroom [hidden]{display:none}
#post #stockroom .stock-grid input{scroll-margin-block:11rem 9rem}
@media(max-width:600px){
 #post #stockroom .bin-search output{position:absolute;top:.45rem;right:0;min-height:1.3rem;font-size:.79em}
 #post #stockroom .bin-search:not([hidden]){top:3.85rem}
 #post #stockroom .joint-options select{padding-inline:.45rem}
}
)atlas"
R"atlas(
/* Skill inspection follows the active party, with a compact per-hit ledger. */
#strike{container:duel-sheet/inline-size;font-variant-numeric:tabular-nums}
#post #strike,#post #strike :is(#result,#outfit,#move-list,.strike-move){scroll-margin-top:6rem}
#post #strike :is(.strike-actor,.strike-target header,#move-list header){display:flex;gap:.45rem 1.2rem;align-items:center;flex-wrap:wrap}
#post #strike :is(.strike-target header,#move-list header){justify-content:space-between}
#post #strike .strike-actor{padding-block:1rem;border-block-end:1px solid var(--rule);background:linear-gradient(100deg,var(--wash),transparent)}
#post #strike .strike-actor .teammate{display:flex;align-items:center;gap:.75rem;font-size:1.2em}
#post #strike .teammate img{margin:0;object-fit:contain;width:3.7rem;height:3.7rem}
#post #strike .strike-actor>div{display:grid}
#post #strike .strike-actor>div span,.strike-target header span{color:var(--efu-secondtext);font-size:.9em}
#post #strike :is(.strike-stats,.hit-line dl){display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:.9em;margin:1.15em 0;padding:0;line-height:1.5}
#post #strike :is(.strike-stats,.hit-line dl)>div{display:block;min-width:0;border:none;padding:0}
#post #strike :is(.strike-stats,.hit-line dl) dt{color:var(--efu-secondtext);font-size:.86em;font-weight:500}
#post #strike :is(.strike-stats,.hit-line dl) dd{margin:0;font-weight:620;font-size:1.1em}
#post #strike .strike-stats dd small{font-size:.8em;color:var(--accent-ink)}
#post #strike .strike-target{border-block:1px solid var(--rule);margin-top:1.25rem;padding-top:.91rem}
#post #strike :is(.strike-target header,#move-list header) :is(h3,h4){margin:0}
#post #strike #move-list{margin-block:2.3rem}
#post #strike details{margin:0;border:0;border-bottom:1px solid var(--rule);background:none;padding:0;border-radius:0}
#post #strike summary{font-weight:600;padding:.88em .1em;cursor:pointer;line-height:1.5;min-height:44px}
#post #strike .strike-move summary{display:grid;gap:.55rem;grid-template-columns:minmax(0,1fr) minmax(0,.54fr) 1rem;align-items:center}
#post #strike .strike-move summary:after{grid-column:3;margin:0;position:static}
#post #strike .strike-move summary b{text-align:right;font-size:1.16em;color:var(--accent-ink)}
#post #strike .strike-move summary small{font-size:.82rem;display:block;color:var(--efu-secondtext);font-weight:450}
#post #strike .strike-move:is([open],:target) summary,#post #strike summary:is(:focus-visible,:hover){background:var(--wash);color:var(--accent-ink)}
#post #strike .strike-move table{display:table;table-layout:fixed;width:100%;margin:1em 0;background:none;border:0;font-size:.95em}
#post #strike .strike-move table :is(th,td){padding:.58em .28em;border:none;border-bottom:1px solid var(--rule);text-align:right;line-height:1.42;background:none;color:inherit}
#post #strike .strike-move table th:first-child{text-align:left}
#post #strike .strike-move table :is(thead tr,tr){background:none}
#post #strike .strike-move table tr.chosen{color:var(--accent-ink);background:var(--wash);font-weight:650}
#post #strike .hit-line{margin:1em 0;padding:.7em .6em;border-inline-start:2px solid var(--accent-ink)}
#post #strike .hit-line dl{gap:.7em;font-size:.9em}
#post #strike .strike-form{display:block;padding:0;background:none;margin:1.5rem 0}
#post #strike fieldset{padding:.8rem 0;margin:.8rem 0;border:0;border-top:1px solid var(--rule);min-width:0}
#post #strike legend{font-weight:650;color:var(--accent-ink);padding-right:1em}
#post #strike .strike-controls{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));align-items:end;gap:.8em 1em;margin-bottom:1em}
#post #strike label{display:grid;min-width:0;gap:.35em;font-size:.9em;font-weight:550}
#post #strike .strike-fx label{grid-template-columns:minmax(0,1fr) 5em;margin:1em 0;align-items:center}
#post #strike .strike-fx label small{display:block;font-weight:420;font-size:.94em}
#post #strike .strike-controls.gear-row{grid-template-columns:minmax(0,3fr) repeat(2,minmax(0,1fr))}
#post #strike :is(input,select){font-size:1rem;width:100%;margin:0;box-sizing:border-box;min-width:0;min-height:44px;padding-inline:.58em}
#post #strike .draft-btn{display:flex;gap:.5em 1.2em;align-items:center;flex-wrap:wrap;margin-block:1rem}
@container duel-sheet (max-width:680px){
 #post #strike :is(.strike-stats,.hit-line dl,.strike-controls,.strike-controls.gear-row){grid-template-columns:repeat(2,minmax(0,1fr))}
 #post #strike .strike-controls.gear-row label:first-child,#post #strike fieldset:nth-of-type(2) .strike-controls label:nth-child(-n+2){grid-column:1/-1}
 #post #strike .strike-move table{font-size:.86em}
 #post #strike .strike-move summary{font-size:.96em}
}
@media(prefers-reduced-motion:no-preference){
 #post #strike .strike-move summary{transition:background .25s,color .25s}
 #post #strike .strike-move[open]>section{animation:bin-shift .35s ease-out}
 #post #strike .teammate img{transition:transform .3s ease-in-out}
 #post #strike .teammate:is(:hover,:focus-visible) img{transform:translateY(-3px) rotate(-4deg)}
}
)atlas"
R"atlas(
#post #rotation{font-variant-numeric:tabular-nums;margin-block:1.2em 2.2em;padding:1rem 0;border-block:1px solid var(--rule);color:inherit}
#post #rotation :is(section,figure,li){scroll-margin-top:5.2rem}
#post #rotation :is(h3,h4,figure,p,nav){margin:0}
#post #rotation .rot-sub{display:flex;align-items:center;justify-content:space-between;gap:.6em;flex-wrap:wrap;margin:1em 0}
#post #rotation h3{font-size:1.42em;font-weight:650;letter-spacing:.08em;color:var(--accent-ink)}
#post #rotation .rot-vs{margin:.55em 0 1em}
#post #rotation .rot-set{display:flex;flex-wrap:wrap;gap:.18em 1.25em;font-size:.9em}
#post #rotation .rot-set :is(a,span){display:inline-flex;min-height:42px;align-items:center}
#post #rotation .rot-set [aria-current]{color:var(--accent-ink);font-weight:700}
#post #rotation .rot-guide{font-size:.92em;margin-block:.55em 1.35em}
#post #rotation .rot-guide p{margin:.6em 0}
#post #rotation ol{margin:0;padding:0;list-style:none}
#post #rotation li{margin:0;padding:0;list-style:none;min-width:0}
#post #rotation li::before,#post #rotation li::marker{content:none}
#post #rotation .rot-order{display:flex;gap:.35em .5em;flex-wrap:wrap;align-items:center}
#post #rotation .rot-order li{display:flex;align-items:center}
#post #rotation .rot-order li:not(:last-child)::after{content:'›';color:var(--accent-ink);padding-left:.45em;opacity:.65}
#post #rotation .rot-order a,#post #rotation .rot-add a{display:inline-flex;align-items:center;min-height:44px;gap:.42em;border:0;text-decoration:none;padding:.2em .44em;box-sizing:border-box;line-height:1.4;font-weight:600;border-radius:.45em;color:inherit}
#post #rotation .rot-order a small{font-size:.8em;opacity:.8}
#post #rotation .rot-order a:is([data-key=s],[data-key=u]){color:var(--accent-ink);font-weight:750}
#post #rotation :is(.rot-order,.rot-add) a:is([aria-current],:hover,:focus-visible){color:var(--accent-ink);background:var(--wash);outline:1px solid var(--accent-ink);outline-offset:1px}
#post #rotation .rot-add{display:flex;flex-wrap:wrap;gap:.35em .6em;align-items:center;padding:.6em 0}
#post #rotation .rot-add a{padding-inline:.7em;border:1px solid var(--rule)}
#post #rotation .rot-add a::before{content:'+';font-weight:400;color:var(--accent-ink)}
#post #rotation .atlas-links{margin:.7em 0}
#post #rotation .atlas-meta{margin:.65em 0;line-height:1.7}
#post #cycle-results{margin-block:1.6em}
#post #cycle-results aside{padding:.6em .85em;border-inline-start:2px solid var(--accent-ink);margin-block:.8em}
#post #rotation .rot-score dd{font-size:clamp(1.35rem,2.8vw,1.85rem);font-weight:560;letter-spacing:-.03em;color:var(--accent-ink)}
#post #rot-trace:not([hidden]){display:block;margin:1.6rem 0;width:100%;max-width:100%;font-size:.88em}
#post #rot-trace figcaption{display:flex;justify-content:center;flex-wrap:wrap;gap:1.2em;margin:0}
#post #rot-trace figcaption span::before{content:'◆';color:var(--pen);margin-right:.35em;font-size:.85em}
#post #rot-trace span:first-child{--pen:#267e83}
#post #rot-trace span:nth-child(2){--pen:#aa692d}
#post #rot-trace span:nth-child(3){--pen:#6467ae}
#post #rot-trace canvas{width:100%;height:clamp(200px,30vw,305px);display:block;cursor:crosshair;touch-action:pan-y}
#post #rot-trace output{min-height:2.8em;display:flex;align-items:center;justify-content:center;text-align:center;font-weight:550}
#post #rotation .rot-team{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,13em),1fr));gap:.7em 1.2em;margin-block:1em}
#post #rotation .rot-team article{display:flex;gap:.7em;align-items:center;min-width:0;padding:0;overflow-wrap:anywhere;line-height:1.6}
#post #rotation .rot-team small{display:block}
#post #rotation .rot-team img{max-width:3.2rem;max-height:3.2rem;object-fit:cover}
#post #rotation :is(.rot-casts,.rot-hits)>li{display:grid;grid-template-columns:8.4em minmax(0,1fr) auto;gap:.28em 1em;align-items:baseline;border-bottom:1px solid var(--rule);padding:.8em .3em;overflow-wrap:anywhere;line-height:1.55}
#post #rotation .rot-hits>li{grid-template-columns:minmax(0,1fr) auto}
#post #rotation .rot-casts>li small{grid-column:2/-1}
#post #rotation .rot-hits>li small{grid-column:1/-1}
#post #rotation :is(.rot-hits,.rot-casts) small{font-size:.85em;opacity:.87}
#post #rotation :is(.rot-hits,.rot-casts) li:is(:target,:focus-within,:hover){background:var(--wash)}
#post #rotation time{font-size:.92em;color:var(--accent-ink)}
@container duel-sheet (max-width:580px){
 #post #rotation :is(.rot-hits,.rot-casts)>li{grid-template-columns:minmax(0,1fr) auto;gap:.24em .5em}
 #post #rotation .rot-casts>li :is(time,small){grid-column:1/-1}
 #post #rotation .rot-set{font-size:.85em;gap:.16em .9em}
 #post #rotation .rot-order{font-size:.92em;gap:.35em .1em}
 #post #rotation .rot-add{font-size:.91em}
}
@media(prefers-reduced-motion:no-preference){
 #post #rotation :is(.rot-order a,.rot-add a){transition:transform .22s ease,background .2s,color .2s}
 #post #rotation :is(.rot-order a,.rot-add a):hover{transform:translateY(-2px)}
 #post #rotation .rot-casts li:target{animation:bin-shift .36s ease-out}
}
)atlas"
R"atlas(
#post .atlas .field-count{color:var(--accent-ink);font-weight:600}
#post .atlas .field-tables{min-width:0;margin:1.1em 0 2.4em;scroll-margin-top:6em}
#post .field-intro,#post .field-tables .table-pages{display:flex;align-items:center;justify-content:space-between;gap:.6em;flex-wrap:wrap}
#post .field-intro h3{padding:0;margin:.12em 0;font-size:1.45em;letter-spacing:.04em}
#post .field-intro small,#post .field-intro em{color:var(--accent-ink);font-size:.85em;font-style:normal}
#post .field-intro em{font-size:.65em;font-weight:500;letter-spacing:0;margin-inline-start:.5em}
#post .field-tables .table-pages{padding:.35em 0;font-variant-numeric:tabular-nums}
#post .field-tables .field-toc>summary{cursor:pointer;color:var(--accent-ink);padding:.5em 0}
#post .field-toc>nav,#post .guide-index ol{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,19rem),1fr));gap:0 1.3em;list-style:none;margin:.45em 0;padding:0;max-height:24em;overflow:auto;overscroll-behavior:contain}
#post .guide-index li,#post .field-toc nav a{display:block;border-bottom:1px dashed var(--rule);padding:.58em 0;margin:0;line-height:1.48;font-size:.94em;overflow-wrap:anywhere}
#post .guide-index small,#post .field-scroll a small,#post .star-sources a small,#post .field-sheet h4 a small,#post .field-list a small{display:block;font-size:.84em;color:var(--efu-secondtext)}
#post .field-sheet{margin:1.1em 0 1.65em;min-width:0}
#post .field-sheet h4{display:flex;align-items:center;gap:.75em;margin:0 0 .62em;font-size:1.05em;color:var(--accent-ink);line-height:1.6;overflow-wrap:anywhere}
#post .field-sheet h4:after{content:"";height:1px;flex:1;background:linear-gradient(90deg,var(--rule),transparent)}
#post .field-sheet .field-scroll{overflow-x:auto;max-width:100%;overscroll-behavior-inline:contain}
#post .atlas .field-scroll table{display:table;table-layout:auto;width:100%;margin:0;white-space:normal;border:0;border-spacing:0;border-collapse:collapse;background:none;color:inherit;font-size:.94em;line-height:1.55;overflow-wrap:anywhere;font-variant-numeric:tabular-nums}
#post .atlas .field-scroll tr{background:transparent;border:0}
#post .atlas .field-scroll :is(th,td){text-align:left;border:0;border-bottom:1px solid var(--rule);padding:.78em .62em;vertical-align:middle;background:none;color:inherit;min-width:3em}
#post .atlas .field-scroll thead th{font-weight:600;font-size:.93em;background:var(--wash);color:var(--accent-ink)}
#post .atlas .field-scroll .guide-wide :is(th,td){min-width:6.3em}
#post .field-scroll tbody th{font-weight:600}
#post .field-sheet .field-list{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(16em,100%),1fr));gap:0 1em;list-style:none;margin:0;padding:0;line-height:1.65}
#post .field-sheet .field-list li{margin:0;padding:.5em .2em;border-bottom:1px dashed var(--rule);font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
#post .star-sources dl{display:grid;grid-template-columns:minmax(6em,auto) 1fr;margin:.5em 0}
#post .star-sources :is(dt,dd){border-bottom:1px solid var(--rule);padding:.68em .35em;margin:0;font-weight:400;overflow-wrap:anywhere}
#post .star-sources dt{color:var(--accent-ink)}
#post .star-sources dd{display:flex;gap:.4em 1em;flex-wrap:wrap;min-width:0}
#post .atlas .field-scroll tbody tr:is(:hover,:focus-within),#post .field-list li:hover{background:var(--wash)}
@media(prefers-reduced-motion:no-preference){
 #post .field-scroll tbody tr,#post .field-list li{transition:background .24s var(--ease)}
 #post .field-tables:target .field-sheet{animation:bin-shift .36s ease-out}
}
@media(max-width:900px){
 #post .atlas .field-scroll .guide-wide,#post .atlas .field-scroll .guide-wide :is(tbody,tr){display:block;width:100%}
 #post .atlas .field-scroll .guide-wide thead{position:absolute;width:1px;height:1px;overflow:hidden;clip-path:inset(50%)}
 #post .atlas .field-scroll .guide-wide tbody th{display:block;width:100%;padding:.5em .2em;color:var(--accent-ink);background:var(--wash)}
 #post .atlas .field-scroll .guide-wide tbody td{display:grid;grid-template-columns:minmax(5em,32%) minmax(0,1fr);gap:.7em;padding:.48em .2em;border-bottom:1px dashed var(--rule)}
 #post .atlas .field-scroll .guide-wide tbody td:before{content:attr(data-label);color:var(--efu-secondtext)}
 #post .atlas .field-scroll .guide-wide tr+tr{margin-top:1em}
}
@media(max-width:580px){
 #post .atlas .field-scroll table{font-size:.9em}
 #post .atlas .field-scroll :is(th,td){padding:.62em .34em;min-width:0}
 #post .field-tables .field-versions{font-size:.9em;margin:.1em 0}
 #post .star-sources dl{display:block}
 #post .star-sources dt{border:0;padding-bottom:0}
}
)atlas"
R"atlas(
.wish-desk,.wish-prose,.wish-run,.wish-desk [id]{scroll-margin-top:5.6rem}
.wish-desk textarea{box-sizing:border-box;display:block;width:100%;max-width:100%;min-height:6rem;resize:vertical;padding:.75rem;border:1px solid var(--rule);border-radius:12px;background:var(--wash);color:inherit;font:inherit;letter-spacing:.14em}
.wish-prose{padding-block:1.2rem .65rem}.wish-prose strong,.wish-prose b{color:var(--accent-ink);font-weight:650}
.wish-interval{display:inline-block;margin-inline-end:1rem;white-space:nowrap}
.wish-pair{display:grid;grid-template-columns:minmax(0,1.25fr) minmax(0,1fr);gap:1.3rem;align-items:center}
#post .wish-curve{margin:0;padding:.5rem 1rem .5rem 0;overflow:visible;background:none;font-size:.87rem}
.wish-grid{position:relative;display:flex;flex-direction:column;justify-content:space-between;align-items:flex-end;height:10.8rem;padding-right:calc(100% - 2.5rem);margin-top:1.4rem;font-size:.8rem;line-height:0}
.wish-grid>div{position:absolute;inset:0 0 0 3.3rem;border-block:1px dashed var(--rule);background:linear-gradient(transparent 49.6%,var(--rule) 50%,transparent 50.4%)}
.wish-axis{margin:.6rem 0 0 3.3rem;display:flex;justify-content:space-between}
.wish-grid i,.wish-grid b{position:absolute;bottom:var(--at);left:var(--along);translate:-50% 50%;height:.37rem;aspect-ratio:1;border-radius:100%;background:var(--accent-ink);box-shadow:0 5px 9px color-mix(in srgb,var(--accent-ink) 16%,transparent)}
.wish-grid b{height:.9rem;background:linear-gradient(135deg,#fae6ae,#cc8233 78%);box-shadow:0 2px 6px #a35a292e;rotate:45deg;border-radius:50% 10%}
.wish-grid i:hover{scale:1.6}.wish-focus{display:flex;gap:.4rem 1rem;flex-wrap:wrap;align-items:center}
#post .wish-reel{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:0 1.6rem;margin:1rem 0;padding:0;list-style:none}
#post .wish-reel li{display:flex;align-items:center;gap:.5rem;border-bottom:1px solid var(--rule);min-height:3.65rem;margin:0;padding:.35rem .25rem}
#post .wish-reel li:before{display:none}.wish-reel li>a,.wish-reel li>span{flex:1;min-width:0}.wish-reel li small{font-size:.81rem;white-space:nowrap}
.wish-desk a.teammate{display:inline-flex;align-items:center;gap:.5rem}.wish-reel li.rank5{background:linear-gradient(105deg,transparent,#deab4a22,transparent)}.wish-reel li.rank5 b{color:light-dark(#8e5718,#f9ce82)}.wish-reel li.rank4 b{color:light-dark(#775799,#d5b7ff)}
@media(max-width:760px){#post .wish-reel,.wish-pair{grid-template-columns:minmax(0,1fr);gap:0}.wish-reel li small:last-child{white-space:normal;max-width:3.4em}.wish-grid{height:8rem}}
@media(prefers-reduced-motion:no-preference){.wish-grid i,.wish-reel li{animation:wish-fade .46s cubic-bezier(.2,.7,.17,1) both;animation-delay:calc(var(--seq)*5ms)}.wish-reel li{animation-delay:calc(var(--seq)*45ms)}@keyframes wish-fade{from{transform:translateY(.65rem);opacity:0}to{transform:none;opacity:1}}}
)atlas"
R"atlas(
#body-wrap #post .atlas .wish-act{display:flex;align-items:center;gap:.7rem;flex-wrap:wrap;margin:1rem 0}
#body-wrap #post .atlas .wish-act button{font:inherit;font-weight:600;font-size:.96em;cursor:pointer;min-height:44px;color:var(--accent-ink);border:1px solid color-mix(in srgb,var(--accent-ink) 34%,transparent);border-radius:2em;background:var(--wash);padding:.45em .96em;transition:background .22s,color .22s}
#body-wrap #post .atlas .wish-act button:is(:hover,:focus-visible,[value="10"]){color:white;background:#16675f}
#body-wrap #post .atlas .wish-desk a[aria-current=page],#body-wrap #post .atlas .tool-nav a[aria-current=page]{color:var(--accent-ink);box-shadow:inset 0 -2px;font-weight:700}
#body-wrap #post .atlas .wish-run>nav a{color:var(--accent-ink);min-height:2.4rem;display:inline-flex;align-items:center}
#post .wish-act a{min-height:40px;display:inline-flex;align-items:center;font-size:.88em}#post .atlas #wish-calc{scroll-margin-top:7rem}
)atlas"
R"atlas(
#post .league-guide :is(#contenders,.match-sheet),#post .league-guide{scroll-margin-top:5.5rem}
#post .league-guide .match-sheet{border-top:1px solid var(--rule);padding:1.4em 0}
#post .league-guide .match-sheet :is(h3,h4){margin:0 0 1.1em}
#post .league-guide ol.match-eight{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:1.25em .85em;list-style:none;margin:1em 0 1.5em;padding:0}
#post .match-eight>li{padding:0;margin:0;display:grid;align-content:start;gap:.18rem}
#post .match-eight>li:before{display:none}
#post .match-eight>li :is(.teammate,img){margin:0}
#post .match-eight small{display:block;padding-left:.32rem;color:var(--efu-secondtext);line-height:1.5}
#post .match-eight .match-first small{font-weight:bold;color:var(--accent-ink)}
#post .match-eight .match-first img{filter:drop-shadow(0 .18em .36em #d49d4f69)}
#post .match-unit{display:grid;grid-template-columns:minmax(8rem,1fr) minmax(0,1.8fr) auto;align-items:center;gap:.55rem 1rem;border-top:1px solid var(--rule);padding-block:.8em}
#post .league-guide .teammate{display:inline-flex;align-items:center;gap:.45rem;line-height:1.5}
#post .league-guide .teammate img{width:48px;height:48px;object-fit:contain;flex-shrink:0}
#body-wrap #post .league-guide .atlas-links a[aria-current]{color:var(--accent-ink);box-shadow:inset 0 -2px;font-weight:700}
@media(max-width:1050px){#post .league-guide ol.match-eight{grid-template-columns:repeat(2,minmax(0,1fr))}}
@media(max-width:650px){#post .match-unit{grid-template-columns:minmax(0,1fr) auto;gap:.35em .5em}#post .match-unit>div{grid-column:1 / -1;grid-row:2}#post .league-guide .teammate img{width:39px;height:39px}#post .league-guide .teammate{font-size:.91em;gap:.22rem}#post .match-unit>a:last-child{font-size:.92em}#post .league-guide ol.match-eight{gap:1rem .5rem}}
@media(prefers-reduced-motion:no-preference){#post .match-eight li:focus-within img,#post .match-eight a:hover img{transform:translateY(-3px) rotate(-4deg)}#post .match-eight img{transition:transform .3s}}
)atlas"
R"atlas(
.soul-grid{display:grid;gap:18px;grid-template-columns:repeat(auto-fit,minmax(min(100%,360px),1fr));align-items:start}
.soul-panel{min-width:0;padding:clamp(13px,2.1vw,24px);border:1px solid var(--line);border-radius:18px;background:linear-gradient(140deg,light-dark(#fcfdfff0,#202433),transparent);overflow-wrap:anywhere}
.soul-panel header,.soul-panel .teammate{display:flex;align-items:center;gap:.65rem;flex-wrap:wrap}
.soul-panel header{justify-content:space-between;font-weight:650}
.soul-panel header img{width:58px;height:58px;object-fit:contain}
.soul-panel header>span,.soul-panel small{font-size:.86em;font-weight:500;color:var(--muted)}
.soul-numbers,.soul-pairs{margin:14px 0;font-variant-numeric:tabular-nums}
.report-data .atlas .soul-panel :is(.soul-numbers,.soul-pairs)>div{display:grid;grid-template-columns:auto minmax(0,1fr);gap:8px;border-bottom:1px solid var(--line);padding:8px 0;align-items:baseline}
.report-data .atlas .soul-panel :is(.soul-numbers,.soul-pairs) dd{margin:0;min-width:0;text-align:end;justify-self:end}
.report-data .atlas .soul-panel .soul-pairs dd{line-height:1.65}
.report-data .atlas .soul-panel .soul-echo b{font-weight:650;color:var(--deep)}
.soul-pairs a{display:inline-block;max-width:100%;text-decoration:underline;text-underline-offset:3px;text-decoration-color:var(--line);padding:5px 0}
.soul-pairs a:hover{color:var(--deep)}
.soul-panel p .teammate{display:inline-flex}
.soul-xp{font-size:1rem;font-variant-numeric:tabular-nums}
.soul-xp b{font-size:1.25rem;color:var(--deep)}
.soul-panel .atlas-meta,.soul-pairs{font-size:.84rem}
.soul-form>fieldset{grid-column:1/-1}
#soul-result{scroll-margin-top:96px}
@media(min-width:680px){.soul-form fieldset:first-of-type>div{grid-template-columns:repeat(3,minmax(0,1fr))}.soul-form fieldset:nth-of-type(2)>div{grid-template-columns:repeat(4,minmax(0,1fr))}}
@media(prefers-reduced-motion:no-preference){#soul-result:target .soul-numbers b{display:inline-block;animation:soulReveal .5s cubic-bezier(.22,.61,.36,1) both}
.soul-numbers>div:nth-child(2) b{animation-delay:.06s!important}.soul-numbers>div:nth-child(3) b{animation-delay:.12s!important}.soul-numbers>div:nth-child(4) b{animation-delay:.18s!important}
@keyframes soulReveal{from{opacity:.4;transform:translateY(.32em)}to{opacity:1;transform:none}}}
)atlas"
R"atlas(
.name-list{display:grid;gap:18px;grid-template-columns:repeat(auto-fit,minmax(min(100%,315px),1fr));align-items:start}
.name-strip{padding:clamp(12px,2vw,21px);border-top:2px solid var(--accent-ink);background:linear-gradient(150deg,var(--wash),transparent 85%);min-width:0;overflow-wrap:anywhere;transition:box-shadow .25s ease}
.name-strip header,.name-strip header a{display:flex;align-items:center;gap:12px}
.name-strip header small{display:block;font-size:.8rem;font-weight:500;color:var(--muted);margin-top:3px}
.name-strip header a:hover b{color:var(--accent-ink);text-decoration:underline;text-underline-offset:5px}
.name-strip header img{max-width:52px;object-fit:contain}
.report-data .atlas .name-strip dl>div{display:grid;grid-template-columns:minmax(4.55rem,auto) 1fr;gap:12px;align-items:baseline;padding:7px 0;border-bottom:1px solid var(--line)}
.report-data .atlas .name-strip dt{font-size:.76rem;font-weight:600;color:var(--muted)}
.report-data .atlas .name-strip dd{margin:0;min-width:0;font-size:.93rem}
.name-strip dd span{color:var(--muted);opacity:.65}
.name-strip mark{color:inherit;background:linear-gradient(transparent 61%,color-mix(in srgb,var(--accent-ink) 23%,transparent) 61%);font-weight:700}
.name-strip details{margin:12px 0;font-size:.79rem;line-height:1.65}
.name-strip summary{cursor:pointer;font-weight:600}
.name-strip ul{padding-inline-start:18px}
.name-strip li{margin:6px 0}
#spellings{scroll-margin-top:90px}
#body-wrap #post .atlas form.tool-form.name-fields{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:.8rem 1rem;align-items:end}
#body-wrap #post .atlas form.name-fields>:is(label:first-of-type,div){grid-column:1/-1}
.report-data .atlas .name-fields>div{grid-column:auto;display:flex;align-items:center;gap:10px;flex-wrap:wrap}
.soul-xp{text-wrap:balance}
@media(hover:hover){.name-strip:hover{box-shadow:0 8px 21px #38546d14}}
@media(prefers-reduced-motion:no-preference){#spellings:target .name-strip dl>div{animation:soulReveal .31s ease-out backwards}
#spellings:target .name-strip dl>div:nth-child(2){animation-delay:.04s}#spellings:target .name-strip dl>div:nth-child(3){animation-delay:.08s}}
@media(max-width:360px){#body-wrap #post .atlas form.tool-form.name-fields{column-gap:.5rem}}
)atlas"
R"atlas(
#post .sale-picker{margin:1rem 0 0}
#post :is(.sale-picker,.sale-days) summary{cursor:pointer;color:var(--accent-ink);font-weight:650;padding:.45rem 0}
#post .sale-picker>p{font-size:.88em}
#post .sale-form .sale-picker>div{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(118px,100%),1fr));gap:.3rem .7rem}
#post .sale-form .sale-picker label{display:flex;align-items:center;gap:.6rem;cursor:pointer;min-height:44px;border-bottom:1px solid var(--rule);padding:.25rem}
#body-wrap #post .atlas form.tool-form .sale-picker input{appearance:auto;accent-color:var(--accent-ink);flex:none;width:1.14rem;height:1.14rem;padding:0;margin:0}
#post .sale-form .sale-picker input:checked+span{color:var(--accent-ink);font-weight:700}
@media(hover:hover){#post .sale-picker label:hover{background-color:var(--wash)}}
@media(prefers-reduced-motion:no-preference){#post .sale-picker[open]>div{animation:soulReveal .2s ease-out}#post .sale-picker label{transition:background-color .2s}}
)atlas"
R"atlas(
#post .fit-fields details{border-top:1px dotted var(--rule);padding:.1rem 0}
#post :is(.fit-fields,#fitted) summary{cursor:pointer;padding:.45rem 0;color:var(--accent-ink);font-weight:600}
#post .fit-fields .draft-btn{margin-top:.6rem}
#post #fit :is(#matches,#fitted,#loadout){scroll-margin-top:5rem}
#post #matches{margin-top:2rem}
#post .fit-actor{display:flex;align-items:center;flex-wrap:wrap;gap:1rem;padding:1rem 0;border-top:2px solid var(--accent-ink);background:linear-gradient(100deg,var(--wash),transparent)}
#post .fit-actor>div:last-child{display:grid;gap:.15rem}
#post .fit-actor>div:last-child>b{font-size:1.18rem}
#post :is(.fit-pieces,.fit-ranks){list-style:none;margin:0;padding:0}
#post :is(.fit-pieces,.fit-ranks)>li{list-style:none;padding:0;margin:0;border-bottom:1px dotted var(--rule)}
#post :is(.fit-pieces,.fit-ranks)>li::before{display:none}
#post .fit-ranks>li>a{display:grid;grid-template-columns:1.5rem minmax(0,1fr) minmax(84px,auto);gap:.7rem;align-items:center;border:0;padding:.9rem .45rem;color:var(--efu-fontcolor);font-size:.9rem;line-height:1.5}
#post .fit-ranks>li>a>small{font-size:1.2rem;font-family:Georgia,serif;text-align:center}
#post .fit-ranks>li>a[aria-current]{background:var(--wash);box-shadow:inset 3px 0 var(--accent-ink)}
#post .fit-ranks .fit-items{display:grid;grid-template-columns:repeat(5,minmax(0,1fr));gap:.7rem}
#post .fit-ranks .fit-items span{display:grid;align-content:start;overflow-wrap:anywhere}
#post .fit-items small,#post .fit-score small{color:var(--efu-secondtext);font-size:.78rem}
#post .fit-ranks .fit-items .fit-change,#post .fit-score strong{color:var(--accent-ink);font-weight:700}
#post .fit-score{display:grid;text-align:right;font-variant-numeric:tabular-nums;font-size:1.06rem}
#post .fit-pieces>li{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,.7fr) auto;align-items:center;gap:.5rem;padding:.65rem 0}
#post .fit-pieces li>div :is(a,span),#post .fit-pieces li>div{min-width:0;overflow-wrap:anywhere}
#post .fit-pieces li>div,#post .fit-pieces li>div>a{display:flex;align-items:center;gap:.55rem}
#post .fit-pieces li>div span{display:grid;font-size:.93rem}
#post .fit-pieces li>div img{width:44px;height:44px;object-fit:contain}
#post .fit-impact{margin:.5rem 0}
#post .fit-impact>div{display:grid;grid-template-columns:minmax(0,1fr) auto;align-items:baseline;gap:.8rem;padding:.58rem 0;border-bottom:1px dotted var(--rule);font-size:.92rem}
#post .fit-impact dd{text-align:right;margin:0;font-variant-numeric:tabular-nums;color:var(--accent-ink);font-weight:600}
#post .fit-impact dd small{display:inline-block;min-width:4rem}
@media(max-width:770px){#post .fit-ranks .fit-items{grid-template-columns:repeat(3,minmax(0,1fr))}
#post .fit-fields fieldset>div{grid-template-columns:repeat(2,minmax(0,1fr))}
#post .fit-pieces>li{grid-template-columns:minmax(0,1fr) auto}
#post .fit-pieces nav{grid-column:1/-1;margin:0}}
@media(max-width:540px){#post .fit-ranks>li>a{grid-template-columns:2rem minmax(0,1fr);padding:.7rem .55rem;gap:.35rem}
#post .fit-ranks .fit-items{grid-column:1/-1;grid-row:2;grid-template-columns:repeat(2,minmax(0,1fr));gap:.4rem .6rem}
#post .fit-ranks .fit-items span{display:block}
#post .fit-ranks .fit-items small{display:block}
#post .fit-score{grid-row:1;grid-column:2;display:flex;align-items:baseline;flex-wrap:wrap;justify-content:end;gap:.5rem}
#post .fit-pieces>li{grid-template-columns:minmax(0,1fr);gap:.2rem}
#post .fit-impact dd small{display:block}
#post .fit-casts fieldset>div{grid-template-columns:1fr}
#post .fit-casts fieldset label{grid-template-columns:minmax(0,1fr) 4rem;align-items:center;grid-template-rows:auto}}
@media(hover:hover){#post .fit-ranks>li>a:hover{background-color:var(--wash)}}
@media(prefers-reduced-motion:no-preference){#post .fit-ranks>li>a{transition:color .15s,background-color .18s}
#post #matches:target .fit-ranks>li,#post #fitted:target .fit-pieces>li{animation:soulReveal .29s ease-out both}
#post :is(#matches,#fitted):target li:nth-child(2){animation-delay:.04s}
#post :is(#matches,#fitted):target li:nth-child(3){animation-delay:.08s}
#post :is(#matches,#fitted):target li:nth-child(4){animation-delay:.12s}
#post :is(#matches,#fitted):target li:nth-child(5){animation-delay:.16s}}
)atlas"
R"atlas(
#eggrun :is(section,form,details,.map-list [id],.map-pin) {scroll-margin-top:5rem}
#eggrun .walk-first,#eggrun .walk-trade li,#eggrun .walk-clock {display:flex;align-items:center;gap:.35rem 1rem;flex-wrap:wrap}
#eggrun :is(.walk-first,.walk-trade li) span {margin-inline-start:auto;font-variant-numeric:tabular-nums}
#eggrun .walk-first {border-block-end:1px solid #779ba745;padding-block-end:.45rem}
#eggrun .walk-farms {display:grid;grid-template-columns:repeat(auto-fit,minmax(min(14rem,100%),1fr));gap:1rem}
#eggrun .walk-farms section {border-block-start:2px solid #70999188}
#eggrun .walk-farms :is(h4,h5) {margin:.65rem 0 .35rem}
#eggrun .walk-farms h5 {font-size:.94em;font-weight:500}
#eggrun .walk-farms ul {margin:.15rem 0 .5rem;padding-inline-start:1.25rem;font-size:.95em}
#eggrun :is(ul.walk-trade,ul.walk-pool) {padding:0;list-style:none}
#eggrun :is(.walk-trade,.walk-pool) li {margin:0;padding:.4rem .25rem;border-block-end:1px dotted #799da647}
#eggrun .walk-pool li {display:grid;grid-template-columns:2.55rem minmax(0,1fr) minmax(4em,max-content) minmax(6em,max-content);gap:.45rem;align-items:center}
#eggrun .walk-pool img {max-width:100%;margin:0}
#eggrun .walk-pool span {text-align:end;font-variant-numeric:tabular-nums}
#eggrun .walk-pool .walk-active {background:linear-gradient(90deg,#60ac9e25,transparent);border-inline-start:2px solid #4b9280}
#post #eggrun form.walk-form fieldset>div {grid-template-columns:repeat(auto-fit,minmax(min(13.5rem,100%),1fr))}
#post #eggrun .map-caption b {margin-inline-end:.3rem}
#post #eggrun .map-scene .map-pin:first-of-type {background:#135956}
#eggrun .walk-options>div {display:grid;grid-template-columns:repeat(auto-fit,minmax(min(15rem,100%),1fr));margin-block:.35rem}
#body-wrap #post #eggrun form.tool-form .walk-skip {display:flex;flex-direction:row;align-items:center;gap:.45rem;cursor:pointer;padding:.3rem 0;min-height:2.7rem}
#body-wrap #post #eggrun form.tool-form .walk-skip input[type=checkbox] {min-width:1.1rem;width:1.1rem;height:1.1rem;margin:0;padding:0;flex:0 0 auto;appearance:auto;accent-color:#42887d}
#eggrun .walk-options summary {min-height:2.55rem;cursor:pointer;padding:.45rem 0}
#eggrun .walk-clock[hidden],#eggrun .walk-clock [hidden] {display:none}
#eggrun .walk-clock button {background:none;color:inherit;border:1px solid #7496b48f;cursor:pointer;min-height:2.55rem;border-radius:.5rem;padding:.35rem .7rem}
#eggrun .walk-clock time {font-variant-numeric:tabular-nums;font-weight:650}
#eggrun .walk-clock p {width:100%}
@media(max-width:560px){
#eggrun .walk-pool li {grid-template-columns:2rem auto auto;gap:.15rem .55rem}
#eggrun .walk-pool li>:first-child {grid-row:1/3}
#eggrun .walk-pool li>:nth-child(2) {grid-column:2/4}
#eggrun .walk-pool li>:nth-child(3) {text-align:start}
#eggrun .walk-pool li span {font-size:.93em}
#eggrun .walk-trade li {padding:.5rem .15rem;gap:.15rem .5rem}
}
)atlas"
R"atlas(
#regions :is(section,summary,form){scroll-margin-top:5rem}
#regions .atlas-links>b{align-self:center;margin-inline-end:.55rem}
#region-goals {counter-reset:travel 0 experience 0}
#regions .travel-group{margin:.8rem 0;border-top:1px solid #7495a64a}
#regions .travel-group h4{padding:.5em 0;margin:0;font-weight:650}
#regions :is(.travel-group ul,.walk-trade,.travel-rewards ol){padding:0;margin:.15rem 0;list-style:none}
#regions .travel-group li{display:grid;grid-template-columns:auto minmax(0,1fr) auto;align-items:center;gap:.38rem .75rem;margin:0;padding:.35em 0;border-top:1px dotted #7a9ba544}
#regions .travel-group li>div:first-child{display:flex;flex-wrap:wrap;max-width:6rem}
#regions .travel-group li>div:nth-child(2){display:flex;flex-wrap:wrap;align-items:baseline;gap:.2em .8em}
#regions .travel-group input:checked{counter-increment:travel 1 experience var(--xp)}
#regions .travel-group label{cursor:pointer;display:inline-flex;align-items:center;gap:.3rem;min-width:2rem;min-height:2.15rem}
#regions .travel-group input{width:1.16rem;height:1.16rem;accent-color:#14796f;margin:0;cursor:pointer}
#regions .travel-group li:has(:checked):not(:has(:not(:checked)[type=checkbox])){background:linear-gradient(100deg,#7cbbac24,transparent)}
#regions .travel-group small{width:100%}
#regions .travel-group :is(span,small),#regions .walk-trade span {font-size:.9em;font-variant-numeric:tabular-nums;color:var(--efu-secondtext)}
#regions .travel-sum b:first-of-type:after{content:counter(travel)}
#regions .travel-sum b:last-of-type:after{content:counter(experience)}
#regions .travel-rewards{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,19rem),1fr));gap:1.5em}
#regions .travel-rewards li,#regions .walk-trade li{padding:.65em .35em;border-top:1px dotted #7a9ba55c;margin:0}
#regions .travel-rewards li div,#regions .walk-trade li{display:flex;gap:.22em .7em;align-items:baseline;flex-wrap:wrap;font-variant-numeric:tabular-nums}
#regions .travel-rewards strong,#regions .walk-trade span{margin-inline-start:auto}
#regions .travel-next{background:linear-gradient(100deg,#6faf9e24,transparent);border-inline-start:2px solid #398778}
#regions .travel-rewards li p{margin:.25rem 0;font-size:.9em}
#post #regions .tool-form fieldset>div{grid-template-columns:repeat(auto-fit,minmax(min(10rem,100%),1fr))}
@media(max-width:500px){#regions .travel-group li>div:first-child{max-width:3rem}#regions .travel-rewards li div{font-size:.93em}#regions .travel-group li{gap:.2rem .42rem}}
)atlas"
R"atlas(
#device,#compatibility{scroll-margin-top:5rem}
#device h3{margin:.3em 0}
#device .client-report{padding:.65em 0}
#device .client-report p{margin:.5em 0;line-height:1.65}
#device .client-list{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(17rem,100%),1fr));column-gap:1.4rem}
#device .client-list div{border-top:1px solid #87a6b95c;padding:.75rem 0}
#device .client-list dt{font-weight:700;font-size:.95em}
#device .client-list dd{margin:0;line-height:1.6;font-variant-numeric:tabular-nums}
#device .client-list dd small{display:block;font-size:.95em;margin-top:.25em}
#body-wrap #post #device .atlas-links{gap:.45em 1.1em;margin:.35rem 0}
#body-wrap #post #device .atlas-links a{padding:.54em 0;line-height:1.6;min-height:40px}
#body-wrap #post #device .atlas-links a[aria-current]{color:var(--accent-ink);box-shadow:inset 0 -2px currentColor}
#body-wrap #post #device .client-report{isolation:isolate;position:relative;margin-block:.65rem;overflow:hidden;padding:1.1em 0 .5em}
#device .client-report:before{content:"";position:absolute;z-index:-1;inset:0 0 auto auto;height:12rem;width:min(96%,44rem);background:var(--valley,var(--winter)) center 38% /cover no-repeat;opacity:.68;mask-image:radial-gradient(ellipse 90% 75% at 100% 27%,black 15%,transparent 89%)}
#device .client-report:has(.client-result):before{background-image:var(--city,var(--winter))}
#body-wrap #post #device .client-report h3{margin:.2em 0}
#body-wrap #post #device .client-list{margin-top:1.1rem}
#body-wrap #post #device .client-list dd{overflow-wrap:anywhere}
#body-wrap #post #device .client-report [data-match="1"] strong{color:light-dark(#9a321d,#ffcda7)}
#body-wrap #post #device .client-report :is([data-match="2"],[data-match="3"]) strong{color:var(--accent-ink)}
@media(max-width:610px){#device .client-report:before{height:8rem;width:73%;opacity:.47;mask-image:radial-gradient(ellipse 80% 70% at 100% 32%,black 0%,transparent 93%)}}
@media(prefers-reduced-motion:no-preference){#device .client-report:before{transition:transform .9s ease-out}#device .client-report:hover:before{transform:translateX(-.25em) scale(1.045)}}
#device .client-result{font-size:1.08em}
#post #device .tool-form fieldset>div{grid-template-columns:repeat(auto-fit,minmax(min(16rem,100%),1fr))}
#post #device .tool-form fieldset>p{margin:0 0 .5em;line-height:1.6;font-size:.95em}
#post #device .tool-form select{max-width:100%;text-overflow:ellipsis}
@media print{#device .tool-form,#device nav{display:none}#compatibility{break-inside:avoid}}
)atlas"
R"atlas(
#island,#isle-results,.isle-list li{scroll-margin-top:5rem}
#body-wrap #post #island .atlas-links a[aria-current]{color:var(--accent-ink);box-shadow:inset 0 -2px}
#post #island .isle-index,#post #island .isle-groups{gap:.1em 1.05em}
#island .isle-index small{font-weight:400;font-variant-numeric:tabular-nums}
#post #island .isle-index a,#post #island .isle-groups a{line-height:2.5}
#body-wrap #post #island .isle-list{display:grid;gap:0 1.5em;grid-template-columns:repeat(auto-fit,minmax(min(325px,100%),1fr));padding:0;list-style:none;counter-reset:isle}
#post #island .isle-list li{position:relative;min-width:0;line-height:1.65;padding:1.1em 0 .9em;border-top:1px solid #789bae56;counter-increment:isle;margin:0;overflow-wrap:anywhere}
#post #island .isle-list li:target{background:linear-gradient(100deg,#6cbaaf26,transparent)}
#post #island .isle-list li:has(input:checked){background:linear-gradient(130deg,#8ccc9a21,transparent)}
#island .isle-list input{width:1.2em;height:1.2em;margin:0;accent-color:var(--accent-ink)}
#island .isle-list label{display:flex;align-items:center;gap:.65em;min-height:44px;cursor:pointer}
#island .isle-list li:before{content:counter(isle,decimal-leading-zero);float:right;font-variant-numeric:tabular-nums;font-size:.9em;color:var(--efu-secondtext);padding-inline-start:.55em}
#island .isle-list dl{margin:.65rem 0}
#island .isle-list dl div{display:grid;grid-template-columns:34% minmax(0,1fr);gap:.6em;margin:.24em 0}
#island .isle-list dt{color:var(--efu-secondtext);font-size:.91em}
#island .isle-list dd{margin:0;font-variant-numeric:tabular-nums}
#post #island .isle-list :is(p,nav){margin:.35rem 0}
#island .isle-extra strong{font-size:1.15em;color:var(--accent-ink)}
#post #island .tool-form>div{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(11rem,100%),1fr))}
#post #island .tool-form>div:last-child{display:flex;align-items:center}
#post #island .tool-form :is(input,select){max-width:100%}
#body-wrap #post #island .tool-form>div:last-child{margin-top:.65em}
#body-wrap #post :is(#isle-results,#region-goals) .ink-settings:not([hidden]){display:flex;flex-wrap:wrap;gap:.45em 1.5em;align-items:center}
#body-wrap #post :is(#isle-results,#region-goals) .ink-settings label:not([hidden]){display:inline-flex;align-items:center;gap:.4em;min-height:44px;cursor:pointer}
#body-wrap #post :is(#isle-results,#region-goals) .ink-settings input{width:1.1em;height:1.1em;accent-color:var(--accent-ink)}
#body-wrap #post #isle-results .ink-settings[hidden]+p{display:none}
#body-wrap #post #island .isle-list{margin:1.15rem 0 0}
#island .isle-list dd{overflow-wrap:anywhere}
#island .isle-list dt{text-wrap:balance}
#island .isle-index{position:relative;isolation:isolate;padding:.36em 0}
#island .isle-index:before{content:"";position:absolute;inset:0;z-index:-1;background:var(--lake,var(--winter)) center 54%/cover;opacity:.16;mask-image:linear-gradient(90deg,transparent,#000 88%,transparent)}
#post #island .isle-list .isle-extra{font-variant-numeric:tabular-nums}
#body-wrap #post #island .isle-list a{overflow-wrap:anywhere}
@media(min-width:981px){#island .isle-list li{padding-right:.36em}}

)atlas"
R"atlas(
#rating,#rank-board{scroll-margin-top:5rem}
#post #rating #sheet-match{scroll-margin-top:1rem}
#body-wrap #post .atlas .atlas-nav .shelf a:after{inset-inline:.5em;transform-origin:center}
#body-wrap #post .atlas .pending-record a{display:inline-flex;align-items:center;min-height:44px;color:var(--accent-ink);font-weight:600}
#body-wrap #post #rating .tool-form>div:first-of-type{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(17rem,100%),1fr));gap:.55em 1em}
#post #rating .tool-form>div:last-child{margin-top:.65em}
#post #rating .tool-form select{max-width:100%;text-overflow:ellipsis}
#post .rank-line{display:grid;grid-template-columns:clamp(3em,8%,5em) minmax(0,1fr);align-items:stretch;border-top:1px solid var(--rule);margin:0}
#rating .rank-line>b{display:flex;align-items:center;justify-content:center;text-align:center;font-size:1.08em;color:var(--accent-ink);background:linear-gradient(106deg,#6eb7ae16,transparent)}
#post #rating .rank-line ul{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(220px,100%),1fr));gap:.35rem 1rem;list-style:none;margin:0;padding:.65em 0 .65em .25em}
#post #rating .rank-line li{display:grid;grid-template-columns:minmax(0,1fr) auto;align-items:center;gap:.25em;padding:0;margin:0;min-width:0}
#post #rating .rank-line li:before{display:none}
#post #rating .rank-line a{display:flex;align-items:center;gap:.55em;min-height:56px;line-height:1.4;padding:.3em .15em}
#post #rating .rank-line small{display:block;font-size:.82em;color:var(--efu-secondtext)}
#post #rating .rank-line em{color:var(--accent-ink);padding-right:.3em;font-size:.95em;font-style:normal}
#post #rating .rank-line .rank-pick{background:linear-gradient(97deg,#6eb7ae33,transparent)}
#post #rating .rank-line img{width:52px;height:52px;object-fit:contain;border-radius:44% 44% 47% 47%;margin:0;flex-shrink:0}
#post #rating .rank-line a span{min-width:0;overflow-wrap:anywhere;font-weight:650}
#post #rating .rank-person .teammate{display:flex;gap:.5em;align-items:center}
#post #rating .rank-person{isolation:isolate;position:relative}
#post #rating .rank-person:before{content:"";position:absolute;inset:0 0 auto auto;width:min(85%,28rem);height:10em;z-index:-1;opacity:.4;background:var(--woods,var(--winter)) center 43%/cover;mask-image:radial-gradient(ellipse 80% 62% at 94% 18%,black,transparent)}
#post #rating .rank-notes{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(256px,100%),1fr));gap:.6em 1.5em}
#post #rating .rank-notes h4{margin:.5em 0}
#post #rating .rank-notes p{margin:.35em 0}
#post #rating .rank-notes details{min-width:0}
#post #rating .rank-person dl{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(235px,100%),1fr));padding:0;column-gap:1.5em}
#post #rating .rank-person dl div{display:flex;align-items:center;justify-content:space-between;gap:.4em;border-bottom:1px dotted var(--rule);padding-block:.38em}
#post #rating .rank-person dd{color:var(--accent-ink);margin:0;white-space:nowrap;font-weight:650}
#post #rating .rank-person dt a[aria-current]{box-shadow:inset 0 -2px var(--accent-ink)}
@media (prefers-reduced-motion:no-preference){#post #rating .rank-line a img{transition:transform .38s cubic-bezier(.2,.8,.2,1)}#post #rating .rank-line a:is(:hover,:focus-visible) img{transform:translateY(-2px) scale(1.1)}}
@media(max-width:440px){#rating .rank-line>b{font-size:.9em}#post #rating .rank-line a{gap:.35em}#post #rating .rank-line img{width:38px;height:38px}#post #rating .rank-line em{font-size:.86em}}
)atlas"
R"atlas(
#tiers,#my-board,#candidates{scroll-margin-top:5rem}
#body-wrap #post #tiers form#tier-maker{display:block;width:100%;padding:0;margin:0;max-width:none;background:none;border:none}
#body-wrap #post #tier-maker :is(button,label,input,select){width:auto;min-width:0;max-width:100%;box-shadow:none}
#body-wrap #post #tier-maker :is(input,select){padding:.25em .3em}
#body-wrap #post #tier-maker .tier-cards input{padding:0}
#body-wrap #post #tiers{--folio:color-mix(in srgb,var(--efu-card-bg,#fff) 94%,transparent)}
#body-wrap #post #tiers :where(input,button,select,label){min-width:0;max-width:100%;font-size:1em;font-family:inherit}
#body-wrap #post #tiers button{display:inline-flex;justify-content:center;align-items:center;cursor:pointer;border:1px solid var(--rule);padding:.4em .82em;min-height:42px;font-weight:620;line-height:1.38;border-radius:.8rem;background:transparent;color:inherit}
#body-wrap #post #tiers [hidden]{display:none!important}
#body-wrap #post #tiers :is(button,a):focus-visible{outline:2px solid var(--accent-ink);outline-offset:2px}
#body-wrap #post #tiers button:hover{background:#75a7a21e}
#body-wrap #post #tiers :where(.tier-options,.tier-bar,.tier-find,.tier-controls>div){display:flex;flex-wrap:wrap;gap:.45em .8em;align-items:center;margin:.75em 0}
#body-wrap #post #tiers :where(.tier-find,.tier-controls) :is(input,select){border:1px solid var(--rule);background:transparent;color:inherit;border-radius:.52em;min-height:43px;padding:.36em .6em}
#body-wrap #post #tiers .tier-find input{flex:1 0 min(12em,100%)}
#body-wrap #post #tiers .tier-find label{display:flex;gap:.5em;align-items:center}
#body-wrap #post #tiers .tier-controls>div{gap:.45em;border-top:1px dotted var(--rule);padding-top:.38em}
#body-wrap #post #tiers .tier-controls input[type=color]{width:43px;padding:.2em}
#body-wrap #post #tiers .tier-controls label{display:flex;align-items:center;gap:.36em;width:min(13em,calc(100% - 11em))}
#body-wrap #post #tiers .tier-controls label input{width:100%;flex:1}
#body-wrap #post #tiers .tier-folio{border-top:1px solid var(--rule)}
#body-wrap #post #tiers .tier-folio summary:has(+ul input:checked){font-weight:700}
#body-wrap #post #tiers .tier-folio summary,#body-wrap #post #tiers .tier-controls summary{padding:.7em 0;font-weight:640;color:var(--accent-ink);cursor:pointer}
#body-wrap #post #my-board{position:relative;isolation:isolate;padding:0;border:0;margin-block:.85em}
#body-wrap #post #my-board>header{display:flex;align-items:center;justify-content:space-between;gap:.3em;padding:1.2em .85em .8em;position:relative;overflow:hidden;border-block:1px solid var(--rule)}
#body-wrap #post #my-board>header:before{content:"";position:absolute;inset:0;background:var(--city,var(--winter)) 50% 61%/cover;opacity:.23;mask-image:linear-gradient(95deg,transparent,#000 58%,transparent 98%);z-index:-1}
#body-wrap #post #my-board>header h3{margin:0;letter-spacing:.05em}
#body-wrap #post #my-board>header small{font-size:.92em;font-variant-numeric:tabular-nums;white-space:nowrap}
#body-wrap #post #tiers .tier-band{display:grid;grid-template-columns:clamp(4.4em,12%,7.5em) minmax(0,1fr);align-items:stretch;min-height:78px;gap:.6em;border-bottom:1px solid var(--rule);margin:0;background:linear-gradient(98deg,color-mix(in srgb,var(--ink) 11%,transparent),transparent 47%)}
#body-wrap #post #tiers #tier-maker .tier-band>button{font-family:system-ui,sans-serif;min-width:0;font-size:1.16em;border:none;border-radius:0;overflow-wrap:anywhere;padding:.48em .28em;border-inline-start:3px solid var(--ink);background:color-mix(in srgb,var(--ink) 6%,transparent)}
#body-wrap #post #tiers .tier-band:is(:hover,:focus-within,[data-drop]){box-shadow:inset 0 0 0 1px var(--ink)}
#body-wrap #post #tiers .tier-band[data-drop]{background-color:color-mix(in srgb,var(--ink) 18%,transparent)}
#body-wrap #post #tiers .tier-cards{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(5.4em,100%),1fr));gap:.66em .42em;align-items:start;list-style:none;margin:0;padding:.62em 0;min-width:0}
#body-wrap #post #tiers .tier-cards li{display:grid;justify-items:center;min-width:0;gap:.2em;text-align:center;line-height:1.4;padding:0;margin:0}
#body-wrap #post #tiers .tier-cards li:before{display:none}
#body-wrap #post #tiers .tier-cards li>a{font-size:.87em;overflow-wrap:anywhere;font-weight:540;line-height:1.4}
#body-wrap #post #tiers .tier-cards .vacant{align-self:center;font-size:.85em;color:var(--efu-secondtext)}
#body-wrap #post #tiers .tier-cards label{display:grid;place-items:center;cursor:grab;position:relative;width:56px;height:56px;margin:0;isolation:isolate}
#body-wrap #post #tiers .tier-cards label input{position:absolute;appearance:none;inset:0;opacity:.001;cursor:pointer;margin:0;width:100%;height:100%;border:0;z-index:2}
#body-wrap #post #tiers .tier-cards label span{display:grid;place-items:center;position:relative;width:100%;height:100%;border-radius:50%;background:radial-gradient(ellipse at 52% 80%,#bcab8429,transparent 75%)}
#body-wrap #post #tiers .tier-cards label img{pointer-events:none;display:block;width:100%;height:100%;max-height:56px;object-fit:contain;margin:0;filter:drop-shadow(0 3px 3px #18384222)}
#body-wrap #post #tiers .tier-cards label input:focus-visible+span{outline:2px dotted currentColor;outline-offset:3px}
#body-wrap #post #tiers .tier-cards label input:checked+span{outline:2px solid var(--accent-ink);background:#4cb5a52a}
#body-wrap #post #tiers .tier-cards label input:checked+span:after{content:'✓';position:absolute;right:-1px;bottom:-2px;background:#206d65;color:white;border-radius:50%;width:1.42em;height:1.42em;font-size:.84em}
#body-wrap #post #tiers .tier-bar{position:sticky;top:4.4em;z-index:6;padding:.5em .35em;background:var(--folio);backdrop-filter:blur(10px);gap:.42em;border-block:1px solid var(--rule)}
#body-wrap #post #tiers .tier-bar button{min-width:42px;max-width:10em;padding:.3em .5em;overflow-wrap:anywhere}
#body-wrap #post #tiers .tier-bar [data-move]{border-block-end:3px solid var(--ink)}
#body-wrap #post #tiers :is(.tier-find,.tier-controls) button[value="0"]{background:#216862;color:#fff}
#body-wrap #post #tiers a[data-share]{color:var(--accent-ink);font-weight:650}
#body-wrap #post #tiers #candidates{scroll-margin-top:10em}
@media(max-width:570px){
 #body-wrap #post #tiers .tier-cards{grid-template-columns:repeat(auto-fill,minmax(min(4.1em,100%),1fr));gap:.54em .24em}
 #body-wrap #post #tiers .tier-cards label{width:46px;height:46px}
 #body-wrap #post #tiers .tier-cards label img{max-height:46px}
 #body-wrap #post #tiers .tier-band{grid-template-columns:3.62em minmax(0,1fr);gap:.22em;min-height:62px}
 #body-wrap #post #tiers #tier-maker .tier-band>button{font-size:.98em}
 #body-wrap #post #tiers .tier-bar{top:3.9em;gap:.28em;padding:.3em .12em}
 #body-wrap #post #tiers .tier-bar button{min-width:38px;min-height:40px;padding:.22em .4em}
 #body-wrap #post #tiers .tier-controls label{width:calc(100% - 10.3em);min-width:7em}
 #body-wrap #post #my-board>header h3{font-size:1.1em}
}
@media(prefers-reduced-motion:no-preference){
 #body-wrap #post #tiers .tier-cards label span,#body-wrap #post #tiers .tier-band{transition:transform .26s ease,background-color .18s ease}
 #body-wrap #post #tiers .tier-cards label:hover span{transform:translateY(-3px) rotate(-4deg)}
}
@media print{body:has(#my-board) :is(header:not(#my-board header),nav,aside,footer,#tiers p,.tier-bar,.tier-options,.tier-controls,#candidates){display:none!important}#my-board .tier-band{break-inside:avoid}}
)atlas"
R"atlas(
#yard,#tally,#yard-work,#grazing,#orchard,.yard-unit{scroll-margin-top:5em}
#body-wrap #post #yard .yard-select{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(15em,100%),1fr));gap:1em}
#body-wrap #post #yard .yard-pair,#body-wrap #post #yard .yard-missing{display:flex;align-items:center;gap:.55em 1.35em;flex-wrap:wrap;margin-block:.8em}
#body-wrap #post #yard .yard-pair>*{width:auto;min-width:0}
#body-wrap #post #yard .yard-pair label{display:flex;align-items:center;gap:.4em;cursor:pointer}
#body-wrap #post #yard .yard-pair input[type=checkbox]{appearance:auto;width:1.23em;height:1.23em;min-height:0;accent-color:var(--accent-ink);margin:0}
#post #yard .yard-missing a{font-size:.89em;border-bottom:1px dotted var(--rule);line-height:2}
#post #yard #tally dl{display:flex;justify-content:space-between;align-items:baseline;gap:.65em;flex-wrap:wrap;margin:1.2em 0 0;padding:.9em .55em;position:relative;isolation:isolate;overflow:hidden;border-block:1px solid var(--rule)}
#post #yard #tally dl:before{content:"";position:absolute;inset:0;background:var(--winter) 50% 53%/cover;opacity:.12;z-index:-1;mask-image:linear-gradient(95deg,transparent,black,transparent)}
#post #yard #tally dl div{flex:1;text-align:center;font-variant-numeric:tabular-nums}
#post #yard #tally dt{white-space:nowrap;font-size:.88em}
#post #yard #tally dd{margin:0;line-height:1.3;font-size:clamp(1.5em,3vw,1.85em);color:var(--accent-ink);font-weight:610}
#body-wrap #post #yard .yard-unit{display:grid;grid-template-columns:minmax(9.4em,1fr) minmax(8.6em,.85fr) minmax(0,2.6fr);gap:.55em 1.2em;align-items:center;border-top:1px solid var(--rule);padding:1.12em .5em;margin:0}
#post #yard .yard-unit:target{background:linear-gradient(91deg,#e7ba6a33,transparent)}
#body-wrap #post #yard .yard-unit>div{min-width:0}
#post #yard .yard-unit>div:first-child strong{display:block;color:var(--accent-ink);line-height:1.4}
#body-wrap #post #yard .yard-unit .teammate{display:flex;align-items:center;gap:.58em;font-weight:660;margin-bottom:.34em}
#post #yard .yard-unit .teammate img{width:50px;height:50px;object-fit:contain;margin:0;filter:drop-shadow(0 3px 4px #14342d16)}
#body-wrap #post #yard .yard-unit label{display:flex;gap:.6em;align-items:center;white-space:nowrap}
#body-wrap #post #yard .yard-unit input{width:5em;max-width:100%;min-width:0}
#post #yard .yard-unit div:nth-child(2)>span{color:var(--efu-secondtext);font-size:.88em}
#post #yard .yard-unit p{margin:.3em 0;font-size:.92em;line-height:1.7}
#body-wrap #post #yard .yard-unit nav{display:flex;flex-wrap:wrap;margin:.36em 0 0;gap:.2em .95em;font-size:.88em}
#body-wrap #post #orchard>button[hidden]{display:none}
#body-wrap #post #orchard>button{font:inherit;padding:.4em 1.2em;background:#216862;color:white;min-height:44px;border-radius:.78em;border:0;cursor:pointer;margin:.4em 1em .4em 0}
@media(max-width:830px){#body-wrap #post #yard .yard-unit{grid-template-columns:minmax(0,1fr) auto;padding:1em .1em;column-gap:.48em}#body-wrap #post #yard .yard-unit>div:last-child{grid-column:1/-1}#body-wrap #post #yard .yard-unit label{gap:.3em}#body-wrap #post #yard .yard-unit input{width:4.3em}}
@media(max-width:420px){#post #yard #tally dl{gap:.34em;padding-inline:.2em}#post #yard #tally dt{font-size:.82em}#post #yard .yard-unit .teammate img{width:40px;height:40px}}
@media(prefers-reduced-motion:no-preference){#post .yard-unit img{transition:transform .4s ease}#post .yard-unit:is(:hover,:focus-within) img{transform:translateY(-3px) scale(1.06)}}
)atlas"
R"atlas(
#post #uses .sale-steps li>div {display:flex;align-items:center;gap:.55rem;color:var(--efu-fontcolor);font-weight:640;font-size:1.03em}
#post #uses .sale-steps li>div:before {font-size:.84em;letter-spacing:.06em;margin-right:.25em}
#post #uses .sale-steps li>div :is(img,picture,.atlas-photo) {display:inline-flex;width:2.15rem;height:2.15rem;object-fit:contain;margin:0;vertical-align:middle}
#post #uses .sale-steps li>span {font-variant-numeric:tabular-nums;font-size:.92em;color:var(--efu-secondtext)}
#post #uses .sale-steps li {border-top:1px solid var(--rule)}
#post #uses :is(select,label,fieldset) {max-width:100%;min-width:0}
#post #uses,#post #delivery,#post #pet-use {scroll-margin-top:6rem}
)atlas"
R"atlas(
#post #verify,#post #comparison {scroll-margin-top:6rem;min-width:0;overflow-wrap:anywhere}
#post #verify form {display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,20rem),1fr));gap:1.4rem 2rem;padding:1rem 0;align-items:start}
#post #verify fieldset {border:none;border-top:1px solid var(--rule);padding:1em 0;margin:0;min-width:0}
#post #verify .compare-card fieldset:first-of-type,#post #verify form .draft-btn {grid-column:1/-1}
#post #verify fieldset>div {display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,9em),1fr));gap:.85em}
#post #verify fieldset legend {padding:0 .8em 0 0;color:var(--accent-ink);font-weight:650}
#post #verify fieldset label {min-width:0;display:flex;flex-direction:column;justify-content:end;align-items:stretch;gap:.34rem;font-size:.95em}
#body-wrap #post #verify fieldset .life-check {
  display:flex;align-items:center;justify-content:start;flex-direction:row;min-height:44px;gap:.6em;cursor:pointer
}
#body-wrap #post #verify .tool-form label.life-check input[type=checkbox] {
  appearance:auto;flex:0 0 auto;width:1.24em;min-width:1.24em;height:1.24em;min-height:1.24em;
  padding:0;margin:0;accent-color:var(--accent-ink)
}
#post #verify input::placeholder {opacity:.9;color:var(--muted)}
#body-wrap #post #verify .field-range {display:none;font-size:.82em;color:var(--muted);font-variant-numeric:tabular-nums}
#body-wrap #post #verify input:user-invalid:not(:placeholder-shown) + .field-range {display:block}
#body-wrap #post #verify fieldset label:has(input[type=number]) {justify-content:flex-start}
#body-wrap #post #verify input:user-invalid {border-color:light-dark(#ad361e,#ff9c87);outline-offset:2px}
#body-wrap #post .atlas .crystal-links {
  margin:1em 0 1.8em;display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,11em),1fr));gap:.7em 1.2em
}
#body-wrap #post .atlas .crystal-links>a:not(.crystal-grade) {grid-column:1/-1;justify-self:start}
#body-wrap #post .atlas .crystal-links a.crystal-grade {
  display:flex;align-items:center;gap:.6em;padding:.48em 0;text-decoration:none;line-height:1.45;min-width:0
}
#body-wrap #post .atlas .crystal-links .crystal-grade img {width:36px;height:36px;margin:0;flex:0 0 36px}
#body-wrap #post .atlas .crystal-links .crystal-grade small {display:block;font-size:.87em;font-weight:500;color:var(--muted)}
#body-wrap #post .atlas .crystal-links .crystal-grade:is(:focus-visible,:hover) span {text-decoration:underline}
@media(max-width:640px) {
  #body-wrap #post .atlas .crystal-links {grid-template-columns:repeat(2,minmax(0,1fr));gap:.6rem}
  #body-wrap #post .atlas .crystal-links a.crystal-grade {display:grid;justify-items:center;gap:4px;font-size:14px;text-align:center}
}
#post #verify fieldset input[type=number],#post #verify select {font-variant-numeric:tabular-nums;min-width:0;width:100%;max-width:100%;height:2.7em}
#post #verify #comparison .atlas-facts {font-variant-numeric:tabular-nums;margin-bottom:1.2em}
#post #verify #comparison h4 {font-size:1.05rem;letter-spacing:.06em;color:var(--accent-ink)}
)atlas"
R"atlas(
#post #verify #comparison .atlas-facts>div {grid-template-columns:minmax(11em,34%) minmax(0,1fr);gap:.85rem}
#post #verify #comparison .atlas-facts dd {font-weight:570;letter-spacing:.018em}
@media(max-width:620px) {
 #post #verify #comparison .atlas-facts>div {display:flex;flex-wrap:wrap;justify-content:space-between;gap:.12rem .75rem;padding:.68rem 0;align-items:baseline}
 #post #verify #comparison .atlas-facts dt {font-size:.93em}
 #post #verify #comparison .atlas-facts dd {color:var(--accent-ink)}
}
)atlas"
R"atlas(
#post .field-scroll tr.field-lineup td {text-align:right;padding:.15em .66em .78em;border-bottom:1px solid var(--rule)}
#post .field-scroll tr.field-lineup small {float:left;color:var(--efu-secondtext);font-size:.91em;line-height:2.1;margin-inline-end:1em}
#post .field-scroll tr:has(+ .field-lineup)>* {border-bottom:0;vertical-align:top}
#post .field-scroll tr.field-lineup a {color:var(--accent-ink);font-weight:600;display:inline-block;min-height:2em}
#post .field-scroll tr.field-lineup a:is(:hover,:focus-visible) {text-decoration:underline;text-underline-offset:.4em}
)atlas"
R"atlas(
.working-desk{max-width:100%;min-width:0}.working-desk :is(h3,h4,legend,strong,span){overflow-wrap:anywhere}
.working-desk .bench-settings,.working-desk .blend-stocks,.heal-comparison{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,14rem),1fr));gap:1rem;align-items:end}
.working-desk .work-form,.working-desk .mixing-form{display:grid;grid-template-columns:minmax(0,1fr);gap:1.2rem}
.working-desk .bench-settings label,.working-desk .blend-stocks fieldset,.working-desk .blend-stocks label{min-width:0;max-width:100%;padding-inline:0;margin:0}
.working-desk .bench-settings :is(select,input),.working-desk .blend-stocks input{width:100%;min-width:0;max-width:100%;min-height:44px;font-variant-numeric:tabular-nums}
.working-desk .blend-stocks fieldset{padding-block:.4rem .7rem;border:0;border-top:1px solid #6c8ca44f}
.working-desk .blend-stocks legend{font-weight:600;font-size:1rem;padding:.1em .6em .1em 0}
.working-desk .blend-stocks fieldset>div{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:.75rem}
.working-desk :is(.bench-actions,.heal-comparison header){display:flex;flex-wrap:wrap;align-items:center;gap:.75rem}
.working-desk .bench-actions{border-top:1px solid #759baa3b;padding-block:1rem}
.working-desk .blend-tally{margin:1rem 0;display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,9rem),1fr));gap:1.2rem}
.working-desk .blend-tally div{background:none;border:0;border-radius:0;box-shadow:none;padding:0;display:block;line-height:1.6}
.working-desk .blend-tally dd,.heal-comparison strong{display:block;font-weight:650;font-size:clamp(1.15rem,1rem + .7vw,1.62rem);font-variant-numeric:tabular-nums;margin:0}
.working-desk .heal-comparison{grid-template-columns:repeat(auto-fit,minmax(min(100%,20rem),1fr));gap:1.4rem;align-items:stretch}
.working-desk .heal-comparison article{padding:1rem .2rem .4rem;min-width:0;border-top:1px solid #7f9bae58;display:flex;flex-direction:column}
.working-desk .heal-comparison header>div{flex:1;min-width:min(9rem,100%)}
.working-desk .heal-comparison h4{font-size:1.16rem;margin:0}
.working-desk .heal-comparison p{margin:.6rem 0}
.working-desk .heal-comparison nav{margin-top:auto}
.working-desk :is(#trips,#decision,#odds,#restore,#blend){scroll-margin-top:6rem}
@media(max-width:535px){.working-desk .bench-settings{gap:.7rem}.working-desk .blend-stocks fieldset>div{gap:.4rem}.working-desk .blend-tally{grid-template-columns:repeat(2,minmax(0,1fr));gap:.75rem}.working-desk .blend-stocks{gap:.3rem}}
)atlas"
R"atlas(
#body-wrap #post .working-desk .tool-form>div:is(.bench-settings,.blend-stocks){display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,13rem),1fr));align-items:end;gap:1rem}
#body-wrap #post .working-desk .tool-form fieldset{min-width:0;width:100%}
#body-wrap #post .working-desk .blend-stocks fieldset>div{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:.65rem}
#body-wrap #post .working-desk .tool-form label :is(input,select){min-width:0;width:100%;max-width:100%;font-size:16px}
#body-wrap #post .working-desk .blend-tally{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,10em),1fr));gap:.5rem 1rem}
#body-wrap #post .working-desk .blend-tally>div{display:block;text-align:start;min-width:0;padding:.5em 0;border-bottom:1px dashed var(--rule)}
#body-wrap #post .working-desk .blend-tally :is(dt,dd){text-align:start;padding:0;margin:0;min-width:0;max-width:100%;line-height:1.5}
#body-wrap #post .working-desk .blend-tally dd{font-size:clamp(1.05rem,1.5vw + .65rem,1.6rem);letter-spacing:0;white-space:nowrap;font-variant-numeric:tabular-nums}
#body-wrap #post .working-desk .heal-comparison header{display:flex;gap:.75rem;align-items:center;flex-wrap:nowrap}
#body-wrap #post .working-desk .pulse-grid{overflow:auto;max-width:100%;margin-block:1em}
#body-wrap #post .working-desk .pulse-grid table{display:table;overflow:visible;min-width:0;width:100%;margin:0;font-variant-numeric:tabular-nums}
#body-wrap #post .working-desk .pulse-grid :is(th,td){min-width:0;width:auto}
#body-wrap #post .working-desk .pulse-grid .pulse-on th[scope=row]{color:var(--accent-ink)}
#body-wrap #post .working-desk .pulse-grid .pulse-on th[scope=row]::before{content:"✦ ";font-weight:500}
#body-wrap #post .working-desk .atlas-links a{display:inline-flex;align-items:center;min-height:2.7em}
@media(max-width:680px){
#body-wrap #post .working-desk .pulse-grid{overflow:visible}
#body-wrap #post .working-desk .pulse-grid :is(table,tbody){display:block;max-width:100%;min-width:0;border:0;padding:0}
#body-wrap #post .working-desk .pulse-grid thead{position:absolute;width:1px;height:1px;overflow:hidden;clip-path:inset(50%);white-space:nowrap}
#body-wrap #post .working-desk .pulse-grid tbody tr{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:.15em .6em;padding:.65em 0;border-bottom:1px solid var(--rule);background:none}
#body-wrap #post #weave .pulse-grid tbody tr{grid-template-columns:repeat(3,minmax(0,1fr))}
#body-wrap #post .working-desk .pulse-grid tbody :is(td,th){border:0;display:block;position:static;padding:0;min-width:0;max-width:100%;font-size:.95rem;line-height:1.6;text-align:start;white-space:normal;overflow-wrap:anywhere;background:none}
#body-wrap #post .working-desk .pulse-grid tbody th,#body-wrap #post #runs .pulse-grid tbody td:last-child{grid-column:1/-1}
#body-wrap #post .working-desk .pulse-grid tbody th{font-size:1rem;font-weight:650}
#body-wrap #post .working-desk .pulse-grid tbody td::before{display:block;content:attr(data-label);line-height:1.6;font-size:.78rem;color:var(--efu-secondtext)}
#body-wrap #post #runs .pulse-grid tbody td:last-child a{white-space:normal}
#body-wrap #post #weave .pulse-grid td:last-child::before{font-size:.73rem}
#body-wrap #post .working-desk .blend-tally{grid-template-columns:repeat(2,minmax(0,1fr));gap:.35rem .8rem}
#body-wrap #post .working-desk .tool-form>div.blend-stocks{gap:.3rem}
#body-wrap #post .working-desk .blend-tally dd{font-size:1.12rem}
}
@media(max-width:415px){
#body-wrap #post .working-desk .pulse-grid tbody tr{grid-template-columns:repeat(2,minmax(0,1fr))}
#body-wrap #post #weave .pulse-grid tbody tr{grid-template-columns:repeat(2,minmax(0,1fr))}
#body-wrap #post #weave .pulse-grid tbody td:last-child{grid-column:1/-1;display:flex;gap:.6em;align-items:baseline}
}
)atlas"
R"atlas(
#body-wrap #post .atlas .tool-nav{display:grid;grid-template-columns:repeat(8,minmax(0,1fr));position:relative;gap:0;margin:0 0 1.35rem;border-bottom:1px solid var(--rule);font-variant-numeric:tabular-nums;isolation:isolate}
#post .tool-nav input[name=tool-section]{position:absolute;overflow:hidden;clip-path:inset(50%);width:1px;height:1px;white-space:nowrap;opacity:.001;margin:0}
#post .tool-nav input[name=tool-section]+label{margin:0;min-height:46px;display:grid;place-items:center;position:relative;font-size:.95rem;font-weight:600;line-height:1.4;cursor:pointer;color:var(--efu-secondtext);transition:color .22s;touch-action:manipulation}
#post .tool-nav input+label:before{content:"";position:absolute;inset:auto 13% 0;height:2px;background:currentColor;transform:scaleX(0);transition:transform .35s cubic-bezier(.16,1,.3,1);transform-origin:center}
#post .tool-nav input+label:after{content:"";position:absolute;bottom:-2px;width:6px;height:6px;background:currentColor;transform:rotate(45deg) scale(0);box-shadow:0 0 6px var(--accent-ink);transition:transform .23s ease}
#post .tool-nav input[name=tool-section]:checked+label{color:var(--accent-ink);font-weight:720}
#post .tool-nav input:checked+label:before{transform:scaleX(1)}
#post .tool-nav input:checked+label:after{transform:rotate(45deg) scale(1)}
#post .tool-nav input:focus-visible+label{outline:2px solid var(--accent-ink);outline-offset:-2px;border-radius:.45rem}
#post .tool-nav #kit-all{grid-column:1/-1;padding:.45rem 0;border-top:1px solid var(--rule)}
#post .tool-nav .kit-tray{display:none;align-items:baseline;grid-template-columns:minmax(0,1fr)}
#post .tool-nav .kit-tray>strong{display:none}
#post #kit-tab-1:checked~#kit-all #kit-1,
#post #kit-tab-2:checked~#kit-all #kit-2,
#post #kit-tab-3:checked~#kit-all #kit-3,
#post #kit-tab-4:checked~#kit-all #kit-4,
#post #kit-tab-5:checked~#kit-all #kit-5,
#post #kit-tab-6:checked~#kit-all #kit-6,
#post #kit-tab-7:checked~#kit-all #kit-7,
#post #kit-tab-0:checked~#kit-all .kit-tray{display:grid}
#post #kit-tab-0:checked~#kit-all .kit-tray{grid-template-columns:5.5rem minmax(0,1fr);padding:.5rem 0}
#post #kit-tab-0:checked~#kit-all .kit-tray+div{border-top:1px dashed var(--rule)}
#post #kit-tab-0:checked~#kit-all .kit-tray>strong{display:block;color:var(--accent-ink);font-weight:620}
#body-wrap #post #kit-all .atlas-links{display:flex;flex-wrap:wrap;align-items:center;gap:0 1.15rem;margin:0;padding:0}
#body-wrap #post #kit-all .atlas-links a{display:inline-flex;align-items:center;justify-content:center;min-width:0;min-height:42px;line-height:1.4;font-size:.94rem;word-break:normal;overflow-wrap:anywhere;padding:.32em .12em;text-align:center;text-decoration:none}
#body-wrap #post .atlas #kit-all .atlas-links a[aria-current=page]{box-shadow:none;text-decoration-color:currentColor;color:var(--accent-ink);text-decoration:underline;text-underline-offset:.4em;text-decoration-thickness:1px}
@media(hover:hover){
 #post .tool-nav input[name=tool-section]+label:hover{color:var(--accent-ink)}
 #post .tool-nav input:not(:checked)+label:hover:before{transform:scaleX(.35)}
}
@media(max-width:760px){
 #body-wrap #post .atlas .tool-nav{grid-template-columns:repeat(4,minmax(0,1fr))}
 #post #kit-tab-0:checked~#kit-all .kit-tray{grid-template-columns:minmax(0,1fr)}
 #post #kit-tab-0:checked~#kit-all .kit-tray>strong{font-size:.87rem;padding:.35rem .2em}
 #body-wrap #post #kit-all .atlas-links{gap:0 .9rem;justify-content:flex-start}
 #body-wrap #post #kit-all .atlas-links a{min-height:44px;font-size:.93rem}
}
@media(prefers-reduced-motion:no-preference){
 @keyframes deck-Lift{from{opacity:.38;transform:translateY(.35em)}to{opacity:1;transform:none}}
 #post .tool-nav .kit-tray{animation:deck-Lift .3s cubic-bezier(.2,.7,.35,1) both}
}
@media(prefers-reduced-motion:reduce){#post .tool-nav input+label,#post .tool-nav input+label:before,#post .tool-nav input+label:after{transition:none}}
@media print{#post .tool-nav{display:none!important}}
)atlas"
R"atlas(
#body-wrap #post .atlas .volume-notes a.book-locations{display:inline-flex;align-items:center;padding:.45em 1em;min-height:44px;background:var(--accent-ink);color:var(--efu-card-bg,#fff);border-radius:2em}
#body-wrap #post .atlas .volume-notes dd a{color:var(--accent-ink);padding:.24em 0;display:inline-block;text-decoration:underline;text-underline-offset:.28em;text-decoration-color:color-mix(in srgb,currentColor 38%,transparent)}
#body-wrap #post .atlas #book-marks{scroll-margin-top:12px}
#body-wrap #post .atlas #staff-roster{scroll-margin-top:4.5em}
#body-wrap #post .atlas #staff-roster[aria-invalid]{border-color:var(--accent-ink);outline:2px dashed var(--accent-ink);outline-offset:3px}
#body-wrap #post .atlas .star-stats{display:flex;flex-wrap:wrap;gap:.4em 1.1em;align-items:center;color:var(--accent-ink);font:650 1.1em/1.6 var(--book);font-variant-numeric:tabular-nums;padding:.7em 0}
#body-wrap #post .atlas .star-sources dd>span{display:inline-flex;gap:.25em;flex-wrap:wrap;align-items:center;max-width:100%;min-width:0}
#body-wrap #post .atlas .star-sources a{min-height:32px;display:inline-flex;align-items:center;gap:.35em;color:var(--accent-ink);font-weight:600}
#body-wrap #post .atlas .star-sources dd:has(img)>span{width:min(100%,290px);padding:.35em 0}
)atlas"
R"atlas(
/* Keep the four report shortcuts in one row. Their labels also work without icon fonts. */
#footer #footer_deal { display:grid;grid-template-columns:repeat(2,minmax(0,6.5rem)) 5rem repeat(2,minmax(0,6.5rem));justify-items:center;gap:.35rem;padding:2rem .8rem 1rem }
#footer #footer_deal .deal_link { margin:0;width:100%;height:auto;min-height:48px;gap:.42rem;border-radius:.75rem;background:transparent;color:var(--efu-fontcolor);font-size:.94rem;font-weight:600 }
#footer #footer_deal .deal_link .ico { color:inherit;width:1.22rem;height:1.22rem;flex:none }
#footer #footer_deal .deal_link:is(:hover,:focus-visible) { color:var(--efu-main);background:var(--efu-card-bg);transform:none }
#footer #footer_deal .footer_mini_logo { margin:0 }
@media(max-width:768px){
 #footer #footer_deal { grid-template-columns:repeat(4,minmax(0,5.1rem));padding-top:1.45rem;padding-bottom:.75rem }
 #footer #footer_deal .deal_link { flex-direction:column;gap:.22rem;line-height:1.45;min-height:60px;font-size:.875rem }
 #footer #footer_deal #footer_mini_logo { display:none }
}
)atlas"
R"atlas(
/* Small, transparent game illustrations keep their complete silhouette and a quiet backdrop. */
.guidebook :is(.chapter-art,.pagination-post>div>a) {--place:var(--valley)}
.guidebook #page-header .chapter-art {overflow:clip}
.guidebook :is(.chapter-art,.pagination-post>div>a):has(>img:is([src*="k_beaver"],[src*="k_floatfish"],[src*="k_gusthawk"],[src*="poster-ByhYzbq6"])) {--place:var(--lake)}
.guidebook :is(.chapter-art,.pagination-post>div>a):has(>img:is([src*="k_leafox"],[src*="k_scareclaw"],[src*="k_snowpup"],[src*="poster-jQ1s4r1p"])) {--place:var(--woods)}
.guidebook :is(.chapter-art,.pagination-post>div>a):has(>img:is([src*="k_mokoon"],[src*="k_tangtang"],[src*="poster-Bk6Pe0fX"])) {--place:var(--city)}
.guidebook #page-header .chapter-art:has(>img:is([src*="/deco/k_"],[src*="/assets/poster-"][src$=".png"])),
.guidebook #body-wrap #post #pagination.pagination-post>div>a:has(>img:is([src*="/deco/k_"],[src*="/assets/poster-"][src$=".png"])) {background:linear-gradient(20deg,#0b253d73,#1c3b5233),#18384c var(--place) center 43%/cover}
.guidebook #page-header .chapter-art #post-cover:is([src*="/deco/k_"],[src*="/assets/poster-"][src$=".png"]) {
  inset:8% 9% auto auto;width:42%;height:78%;object-fit:contain;object-position:center;filter:drop-shadow(0 10px 20px #06192c44);transform-origin:50% 60%
}
.guidebook #body-wrap #post #pagination.pagination-post>div>a img.cover:is([src*="/deco/k_"],[src*="/assets/poster-"][src$=".png"]) { inset:8% 5% auto auto;width:47%;height:84%;opacity:1;object-fit:contain;object-position:center }
.guidebook #body-wrap #post #pagination.pagination-post>.next-post>a img.cover:is([src*="/deco/k_"],[src*="/assets/poster-"][src$=".png"]) { right:auto;left:5% }
.guidebook #page-header .chapter-art #post-cover[src*="/deco/sc_"] {object-position:50% 20%}
@media(max-width:760px){
 .guidebook #page-header .chapter-art #post-cover:is([src*="/deco/k_"],[src*="/assets/poster-"][src$=".png"]) {inset:9% 1% auto auto;width:48%;height:66%}
 .guidebook #page-header .chapter-art:has(#post-cover:is([src*="/deco/"],[src*="/assets/poster-"])) .veil {background:linear-gradient(176deg,#0e183caa,transparent 29%,#101c44ac 78%,#111b3dce),linear-gradient(90deg,#10264677,transparent 85%)}
}
/* Keep the portrait within the panoramic crop on wide screens. */
.guidebook :is(#page-header .chapter-art,#body-wrap #post #pagination.pagination-post>div>a) img[src*="/assets/poster-"][src$=".jpg"] { --focus-y:11% }
.guidebook :is(#page-header .chapter-art,#body-wrap #post #pagination.pagination-post>div>a) img[src*="poster-DGAu94FG"] { --focus-y:57% }
.guidebook :is(#page-header .chapter-art,#body-wrap #post #pagination.pagination-post>div>a) img[src*="poster-Dfn1TQX7"] { --focus-y:5% }
.guidebook :is(#page-header .chapter-art,#body-wrap #post #pagination.pagination-post>div>a) img[src*="poster-C5l-wGlf"] { --focus-y:21% }
.guidebook #page-header .chapter-art #post-cover[src*="/assets/poster-"][src$=".jpg"],
.guidebook #body-wrap #post #pagination.pagination-post>div>a img.cover[src*="/assets/poster-"][src$=".jpg"] { object-position:center var(--focus-y) }
.guidebook :is(#page-header .chapter-art,#body-wrap #post #pagination.pagination-post>div>a) img[src*="/assets/poster-"][src$=".png"] { scale:1.49; transform-origin:center }
.guidebook :is(#page-header .chapter-art,#body-wrap #post #pagination.pagination-post>div>a) img[src*="poster-ByhYzbq6"] { scale:1.98 }
.guidebook :is(#page-header .chapter-art,#body-wrap #post #pagination.pagination-post>div>a) img[src*="poster-jQ1s4r1p"] { scale:2.1 }
.guidebook :is(#page-header .chapter-art,#body-wrap #post #pagination.pagination-post>div>a) img[src*="poster-DxoE0aq3"] { scale:1.87 }
.guidebook #page-header .chapter-art #post-cover[src*="/assets/poster-"][src$=".png"] { top:14%;transform-origin:center }
@media(max-width:760px) {
 .guidebook #page-header .chapter-art #post-cover[src*="/assets/poster-"][src$=".png"] { top:10%;right:1%;width:45% }
}
)atlas"
R"atlas(
/* The small crest is a reading position, not a measure of game results. */
@media screen and (prefers-reduced-motion:no-preference) {
 @supports (animation-timeline:scroll()) {
  .guidebook .read-track,.front.second .read-track {
   height:6px;transform:none;
   background:
    radial-gradient(11px 3px at 50% 100%,transparent 38%,var(--accent-ink,var(--efu-main)) 48% 88%,transparent 100%) 0 0/40px 50% repeat-x,
    radial-gradient(11px 3px at 50% 0,transparent 38%,var(--accent-ink,var(--efu-main)) 48% 88%,transparent 100%) 20px 3px/40px 50% repeat-x;
   animation-name:read-ripple;animation-timeline:scroll(root block)
  }
  @keyframes read-ripple { from {clip-path:inset(0 100% 0 0)} to {clip-path:inset(0);background-position:80px 0,100px 3px} }
 }
}
#post #journal .honor-line label>.ink-star { position:absolute;pointer-events:none;inset:auto;display:block;color:var(--accent-ink);font-size:14px;font-style:normal;line-height:1;z-index:2 }
#post #journal .honor-line label>.ink-star:nth-child(odd) {color:light-dark(#af7318,#f4d694)}
@media(prefers-reduced-motion:reduce){#post #journal .honor-line label>.ink-star{display:none}}
)atlas";
inline constexpr std::string_view atlasStyle{atlasStyleBytes,sizeof(atlasStyleBytes)-1};

} // namespace kibo::web
