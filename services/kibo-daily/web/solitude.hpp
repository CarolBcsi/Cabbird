#pragma once
#include <string_view>

// Solitude 4.0.0 © 2025-present 伍十七 (everfu), Apache-2.0. See solitude.LICENSE.
// https://github.com/everfu/hexo-theme-solitude/tree/982b29d26bf7f7f2636263de62b757e299f3806f
// Styles for the published home, posts and navigation from the official demo.
// Changed for Cabbird: omitted unused widgets, third-party URLs and script-only
// styles. Added the system color preference to the original light/dark palettes.
namespace kibo::web {
inline constexpr std::string_view solitude = R"css(/*! Solitude by everfu | Apache-2.0 | adapted for Cabbird */
@keyframes slide-in {
  from {
    transform: translateY(20px);
    opacity: 0;
  }
  to {
    transform: translateY(0);
    opacity: 1;
  }
}
:root {
  --efu-white: #fff;
  --efu-white-op: rgba(255,255,255,0.2);
  --efu-black: #000;
  --efu-black-op: rgba(0,0,0,0.2);
  --efu-none: rgba(0,0,0,0);
  --efu-gray: #999;
  --efu-gray-op: rgba(153,153,153,0.169);
  --efu-cyan: #00bcd4;
  --efu-cyan-op: rgba(0,188,212,0.169);
  --efu-vip: #e5a80d;
  --efu-speed: #57bd6a;
  --efu-main: var(--efu-theme);
  --efu-main-op: var(--efu-theme-op);
  --efu-main-op-deep: var(--efu-theme-op-deep);
  --efu-main-op-light: var(--efu-theme-op-light);
  --efu-main-none: var(--efu-theme-none);
  --efu-shadow-theme: 0 8px 12px -3px var(--efu-theme-op);
  --efu-shadow-blackdeep: 0 2px 16px -3px rgba(0,0,0,0.15);
  --efu-shadow-main: 0 8px 12px -3px var(--efu-main-op);
  --efu-shadow-blue: 0 8px 12px -3px rgba(40,109,234,0.2);
  --efu-shadow-white: 0 8px 12px -3px rgba(255,255,255,0.2);
  --efu-shadow-black: 0 0 12px 4px rgba(0,0,0,0.05);
  --efu-shadow-yellow: 0px 38px 77px -26px rgba(255,201,62,0.12);
  --efu-shadow-red: 0 8px 12px -3px rgba(238,125,121,0.212);
  --efu-shadow-green: 0 8px 12px -3px rgba(135,238,121,0.212);
  --efu-logo-color: linear-gradient(215deg, #4584ff 0%, #cf0db9 100%);
  --efu-snackbar-time: 5s;
  --global-font-size: 14px;
  --global-bg: #fff;
  --hr-border: #97bcfb;
  --hr-before-color: #6ea2f9;
  --search-bg: #f6f8fa;
  --search-input-color: #4c4948;
  --search-result-title: #4c4948;
  --preloader-bg: #37474f;
  --preloader-color: #fff;
  --tab-border-color: #f0f0f0;
  --tab-botton-bg: #f0f0f0;
  --tab-botton-color: #1f2d3d;
  --tab-button-hover-bg: #dcdcdc;
  --tab-button-active-bg: #fff;
  --sidebar-bg: #f6f8fa;
  --btn-hover-color: #ff7242;
  --btn-color: #fff;
  --btn-bg: var(--efu-main);
  --text-bg-hover: #f6f8fa;
  --light-grey: #eee;
  --text-highlight-color: #1f2d3d;
  --blockquote-color: #6a737d;
  --blockquote-bg: rgba(73,177,245,0.1);
  --reward-pop: #f5f5f5;
  --toc-link-color: #666261;
  --card-box-shadow: 0 3px 8px 6px rgba(7,17,27,0.06);
  --card-hover-box-shadow: 0 3px 8px 6px rgba(7,17,27,0.15);
  --offset: 0px;
  --hlscrollbar-bg: #121212;
  --gap: 0.5rem;
  --radius: 12px;
  --efu-music: var(--efu-main);
  --efu-dock-width: 300px;
  --efu-dock-right: 60px;
  --efu-dock-bottom: 20px;
}
body {
  position: relative;
  min-height: 100%;
  background: var(--efu-background);
  color: var(--efu-fontcolor);
  font-size: 16px;
  font-family: PingFang SC, Hiragino Sans GB, Microsoft YaHei, sans-serif;
  line-height: 2;
  -webkit-tap-highlight-color: transparent;
  margin: 0;
}
* {
  box-sizing: border-box;
}
html {
  line-height: 1.15;
  -webkit-text-size-adjust: 100%;
  text-size-adjust: 100%;
  height: 100%;
  font-size: 20px;
  overflow-y: overlay;
}
main {
  display: block;
}
*::-webkit-scrollbar {
  width: 12px;
  height: 6px;
}
*::-webkit-scrollbar-thumb {
  background: var(--scrollbar-color);
  opacity: 0.5;
  border-radius: 8px;
  cursor: pointer;
  border: 2px solid var(--efu-background);
}
*::-webkit-scrollbar-thumb:hover {
  background: var(--efu-lighttext);
  display: block;
}
*::-webkit-scrollbar-track {
  background-color: transparent;
}
::-webkit-scrollbar-thumb {
  background: var(--efu-card-border);
  opacity: 0.5;
  border-radius: 8px;
  cursor: pointer;
  border: 2px solid var(--efu-background);
}
::-webkit-scrollbar-thumb:hover {
  background: var(--efu-main);
  opacity: 1;
  display: block !important;
}
::-webkit-scrollbar-track {
  background-color: var(--efu-none);
}
::selection {
  background: var(--efu-main);
  color: var(--efu-white);
}
h1 {
  font-size: 2em;
  margin: 0.67em 0;
}
h1,
h2,
h3,
h4,
h5,
h6 {
  padding-top: 0;
  padding-left: 0;
  font-weight: 700;
  position: relative;
  margin: 0.5rem 0;
  color: var(--efu-fontcolor);
}
hr {
  margin: 0.5rem 0;
  border: 1px dashed var(--efu-theme-op);
}
a {
  color: var(--efu-fontcolor);
  text-decoration: none;
  transition: all 0.3s ease 0s;
  overflow-wrap: break-word;
  -webkit-user-drag: none;
}
abbr[title] {
  border-bottom: none;
  text-decoration: underline dotted;
}
b,
strong {
  font-weight: bolder;
}
kbd,
samp {
  font-family: "monospace", monospace;
  font-size: 16px;
}
small {
  font-size: 80%;
}
sub,
sup {
  font-size: 75%;
  line-height: 0;
  position: relative;
  vertical-align: baseline;
}
sub {
  bottom: -0.25em;
}
sup {
  top: -0.5em;
}
button,
input,
optgroup,
select,
textarea {
  font-family: inherit;
  font-size: 100%;
  line-height: 1.15;
  margin: 0;
}
button,
input {
  overflow: visible;
}
input::placeholder {
  color: var(--efu-gray);
}
button,
select {
  text-transform: none;
}
[type=button],
[type=reset],
[type=submit],
button {
  appearance: button;
}
fieldset {
  padding: 0.35em 0.75em 0.625em;
}
legend {
  box-sizing: border-box;
  color: inherit;
  display: table;
  max-width: 100%;
  padding: 0;
  white-space: normal;
}
progress {
  vertical-align: baseline;
}
textarea {
  overflow: auto;
}
[type=checkbox],
[type=radio] {
  box-sizing: border-box;
  padding: 0;
}
[type=number]::-webkit-inner-spin-button,
[type=number]::-webkit-outer-spin-button {
  height: auto;
}
[type=search] {
  appearance: textfield;
  outline-offset: -2px;
}
[type=search]::-webkit-search-decoration {
  appearance: none;
}
input[type=checkbox] + label::before,
input[type=radio] + label::before {
  content: '';
  display: inline-block;
  width: 16px;
  height: 16px;
  border: 1px solid #999;
  background-color: #fff;
  margin-right: 5px;
  vertical-align: middle;
}
::-webkit-file-upload-button {
  appearance: button;
  font: inherit;
}
summary {
  display: list-item;
}
template {
  display: none;
}
[hidden] {
  display: none;
}
input::placeholder {
  color: var(--efu-fontcolor);
}
table {
  width: 100%;
  border-spacing: 0;
  border-collapse: collapse;
  empty-cells: show;
}
@media screen and (max-width: 768px) {
  table {
    display: block;
    overflow-x: auto;
  }
  table::-webkit-scrollbar {
    display: none;
  }
}
table thead {
  background: var(--efu-secondbg);
}
table td,
table th {
  padding: 0.3rem 0.6rem;
  border: var(--style-border-always);
  vertical-align: middle;
  min-width: 100px;
}
button {
  padding: 0;
  outline: 0;
  border: none;
  color: var(--efu-fontcolor);
  background: 0 0;
  cursor: pointer;
}
img {
  border-style: none;
  max-width: 100%;
  transition: all 0.2s ease 0s;
  -webkit-user-drag: none;
}
img:not([src]),
img[src=""] {
  opacity: 0;
}
.is-center {
  text-align: center;
  display: flex;
  flex-wrap: wrap;
  justify-content: center;
  flex-direction: row;
  align-items: center;
}
iframe {
  border-radius: 12px;
}
blockquote {
  border: var(--style-border-always);
  background-color: var(--efu-secondbg);
  color: var(--efu-secondtext);
  border-radius: 8px;
  margin: 0.5rem 0;
  padding: 0.5rem 0.8rem;
}
li,
ul {
  list-style: none;
  display: block;
  margin: 0;
  padding: 0;
}
[data-theme=dark] img {
  filter: brightness(1);
}
b,
strong {
  color: var(--efu-lighttext);
}
i.solitude {
  font-size: 20px;
  line-height: 1;
  font-synthesis: style;
}
#body-wrap {
  display: flex;
  flex-direction: column;
  min-height: 100vh;
  justify-content: space-between;
}
.layout {
  display: flex;
  margin: 0 auto;
  padding: 0 1.5rem;
  width: 100%;
  max-width: 1200px;
}
@media screen and (max-width: 768px) {
  .layout {
    padding: 0;
  }
}
.layout#content-inner {
  position: relative;
  max-width: 1400px;
  flex-grow: 1;
}
.post .layout#content-inner {
  margin-top: 16px;
}
.layout > div:first-child {
  width: calc(100% - 300px);
}
@media screen and (max-width: 1200px) {
  .layout > div:first-child {
    width: 100%;
  }
}
.layout > #post {
  align-self: flex-start;
  animation: slide-in 0.6s 0.1s backwards;
  position: relative;
}
@media screen and (max-width: 768px) {
  .layout > #post {
    box-shadow: none;
    border: none;
    padding: 0 1rem;
  }
}
.layout > #post {
  padding: 0;
}
.show {
  opacity: 1 !important;
  pointer-events: all !important;
}
span.tags-punctuation i {
  font-weight: bold;
  font-size: 12px;
  transition: none;
  margin-right: 2px;
  opacity: 0.4;
}
#post-info span.tags-punctuation i {
  font-size: 14px;
  line-height: 32px;
}
.article-container {
  overflow-wrap: break-word;
}
@media screen and (max-width: 768px) {
  .article-container {
    overflow: hidden;
  }
}
.post .article-container {
  padding: 1rem 2rem;
}
@media screen and (max-width: 768px) {
  .post .article-container {
    padding: 0.5rem 0.5rem 1rem 0.5rem;
  }
}
.article-container iframe {
  border-radius: 12px;
  margin: 0 0 1rem;
}
.article-container a {
  color: var(--efu-fontcolor);
  border-radius: 4px 4px 0 0;
  border-bottom: 2px dotted var(--efu-lighttext);
  font-weight: 700;
}
.article-container p {
  font-size: 0.9rem;
  line-height: 1.7;
  font-weight: 400;
  margin: 0.5rem 0;
  text-align: justify;
  letter-spacing: 0.6px;
}
.article-container blockquote p {
  padding: 0;
  margin: 0;
  font-size: 15px;
}
.article-container img:not(.post_bg) {
  border-radius: 12px;
  object-fit: cover;
  display: block;
  margin: 0.8rem auto;
  max-width: 90%;
  max-height: 450px;
}
.article-container ul,
.article-container ol {
  padding: 0;
  margin-top: 0.4rem;
  list-style: none;
  counter-reset: li 0;
}
.article-container ul li:before,
.article-container ol li:before {
  position: absolute;
  top: 0;
  left: 0;
  color: var(--efu-fontcolor);
  transition: all 0.3s ease-out 0s;
  background: var(--efu-lighttext);
}
.article-container ol > li:before {
  margin-top: 0.65em;
  width: 1.45em;
  height: 1.45em;
  border-radius: 0.725em;
  text-align: center;
  font-size: 0.85em;
  color: var(--efu-white);
  line-height: 1.45em;
}
.article-container ol ul li {
  line-height: 1.7;
}
.article-container ol > li:before {
  content: counter(li);
  counter-increment: li 1;
}
.article-container ol > li > ol > li:before {
  content: counter(li, lower-alpha);
  counter-increment: li;
}
.article-container ol > li > ol > li > ol > li:before {
  content: counter(li, lower-roman);
  counter-increment: li;
}
.article-container.post-content h1,
.article-container.post-content h2,
.article-container.post-content h3,
.article-container.post-content h4 {
  padding-right: 1rem;
  position: relative;
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  transition: all 0.2s ease-out 0s;
}
.article-container.post-content h1 {
  font-size: 1.5rem;
  line-height: 1.3;
}
.article-container.post-content h2 {
  font-size: 1.3rem;
  line-height: 1.3;
  border-top: 1px dashed var(--efu-theme-op);
  padding-top: 1rem;
}
.article-container.post-content h3,
.article-container.post-content h4 {
  font-size: 1.1rem;
  line-height: 1.3;
}
.article-container hr {
  display: flex;
  position: relative;
  margin: 0.5rem 0;
  border-width: 0;
  border-top: 1px dashed var(--efu-theme-op);
}
#aside-content {
  display: flex;
  flex-direction: column;
  gap: var(--gap);
  animation: slide-in 0.6s 0.3s backwards;
  z-index: 10;
  order: 2;
}
@media screen and (min-width: 1200px) {
  #aside-content {
    width: 300px;
  }
}
@media screen and (min-width: 1200px) {
  #aside-content {
    padding-left: 15px;
  }
}
@media screen and (max-width: 1199px) {
  #aside-content .card-widget:not(#card-toc) {
    display: none;
  }
}
#aside-content .card-widget {
  border-radius: var(--radius);
  transition: all 0.3s;
  overflow: hidden;
  background: var(--efu-card-bg);
  box-shadow: var(--efu-shadow-black);
  border: var(--style-border);
  user-select: none;
}
#aside-content .card-widget .item-headline {
  padding-bottom: 0;
  margin-left: 8px;
  font-size: 1em;
  font-weight: 700;
  display: flex;
  align-items: center;
  gap: 5px;
}
#aside-content .card-widget .item-headline i {
  font-size: 18px;
}
#aside-content .card-widget .card-content {
  padding: 1rem 1.2rem;
  min-height: 320px;
  height: 320px;
  position: relative;
  user-select: none;
  display: flex;
  flex-direction: column;
  gap: var(--gap);
}
.card-info {
  position: relative;
}
.card-info::before {
  background: linear-gradient(-25deg, var(--efu-main), var(--efu-main-op-deep));
  position: absolute;
  width: 100%;
  height: 100%;
  left: 0;
  top: 0;
  content: '';
}
.card-info:hover .avatar {
  transform: scale(0);
}
.card-info:hover .description {
  opacity: 1;
}
.card-info .sayhi {
  width: fit-content;
  font-size: 12px;
  background: var(--efu-white-op);
  border-radius: var(--radius);
  cursor: pointer;
  min-width: 100px;
  padding: 2px 10px;
  color: var(--efu-white);
  transition: all 0.3s;
}
[data-theme='dark'] .card-info .sayhi {
  background: var(--efu-black);
}
.card-info .sayhi:hover {
  background: var(--efu-white);
  color: var(--efu-main);
  transform: scale(1.1);
  transition: all 0.3s;
}
[data-theme='dark'] .card-info .sayhi:hover {
  background: var(--efu-black);
  color: var(--efu-white);
}
.card-info .avatar {
  width: 118px;
  height: 118px;
  min-width: 118px;
  min-height: 118px;
  right: calc(50% - 59px);
  top: 90px;
  position: absolute;
  transition: cubic-bezier(0.69, 0.39, 0, 1.21) 0.3s;
  transform-origin: bottom;
}
.card-info .avatar img {
  border-radius: 50%;
  width: 100%;
  height: 100%;
  border: 5px solid var(--efu-card-bg);
  overflow: hidden;
}
.card-info .description {
  width: 100%;
  opacity: 0;
  transition: 0.3s;
  color: var(--efu-card-bg);
  display: flex;
  flex-direction: column;
  line-height: 1.5;
  gap: var(--gap);
}
.card-info .bottom-group {
  position: absolute;
  left: 0;
  bottom: 0;
  width: 100%;
  padding: 1rem;
  display: flex;
  justify-content: space-between;
}
.card-info .bottom-group .left {
  flex: 1;
}
.card-info .bottom-group .left .name {
  font-weight: 700;
  color: var(--efu-card-bg);
  font-size: 20px;
  line-height: 1;
  margin-bottom: 5px;
}
.card-info .bottom-group .left .desc {
  font-size: 12px;
  color: var(--efu-card-bg);
  opacity: 0.6;
  line-height: 1;
}
.card-info .bottom-group .social-icons {
  flex: 1;
)css"
R"css(  display: flex;
  justify-content: flex-end;
  gap: 5px;
}
.card-info .bottom-group .social-icons .social-icon {
  color: var(--efu-fontcolor);
  cursor: pointer;
  display: flex;
  transition: all 0.3s;
}
.card-info .bottom-group .social-icons .social-icon:hover {
  transform: scale(1.1);
}
.card-info .bottom-group .social-icons .social-icon:hover i {
  color: var(--efu-main);
  background: var(--efu-white);
}
.card-info .bottom-group .social-icons .social-icon i {
  background: var(--efu-white-op);
  color: var(--efu-white);
  font-size: 1rem;
  width: 40px;
  height: 40px;
  display: flex;
  align-items: center;
  justify-content: center;
  transition: all 0.3s ease 0s;
  padding: 8px;
  border-radius: 32px;
}
[data-theme='dark'] .card-info .bottom-group .social-icons .social-icon i {
  background: var(--efu-black);
  color: var(--efu-white);
}
#body-wrap.post #aside-content .card-info .description,
#body-wrap.post #aside-content .card-info .bottom-group .name,
#body-wrap.post #aside-content .card-info .bottom-group .desc {
  color: var(--efu-white);
}
.card-webinfo {
  padding: 0.5rem 1rem;
}
.webinfo-item {
  display: flex;
  flex-direction: row;
  justify-content: space-between;
  user-select: none;
  font-size: 14px;
}
.card-tag-cloud {
  overflow: hidden;
  position: relative;
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
  gap: 5px;
}
#aside-content .card-tag-cloud {
  max-height: 360px;
}
#aside-content .card-tag-cloud::after {
  content: "";
  position: absolute;
  bottom: 0;
  left: 0;
  right: 0;
  height: 150px;
  background-image: linear-gradient(to top, var(--efu-card-bg), transparent);
  pointer-events: none;
}
.card-tag-cloud a {
  color: var(--efu-fontcolor);
  padding: 0 0.3rem;
  font-size: 0.8rem;
  border-radius: 8px;
  transition: 0.3s;
}
.card-tag-cloud a:hover {
  background: var(--efu-lighttext);
  color: var(--efu-card-bg);
  box-shadow: var(--efu-shadow-theme);
}
.card-tag-cloud a sup {
  opacity: 0.6;
  margin-left: 2px;
}
#card-toc:hover .toc-content .toc-link:not(.active) span {
  filter: blur(0);
  opacity: 1;
}
@media screen and (min-width: 901px) {
  #card-toc {
    right: 0;
    padding: 0.5rem;
  }
}
@media screen and (max-width: 1200px) {
  #card-toc {
    position: fixed;
    right: 3rem;
    bottom: 1rem;
    z-index: 100;
    max-width: 380px;
    max-height: calc(100% - 60px);
    width: calc(100% - 80px);
    transition: transform 0.3s;
    transform: scale(0);
    transform-origin: right bottom;
    padding: 0.5rem;
  }
  #card-toc.open {
    transform: scale(1);
  }
}
#card-toc .toc-content {
  overflow-y: auto;
  max-height: calc(100vh - 300px);
}
#card-toc .toc-content * > .toc-item > .toc-child {
  margin-left: 10px;
  transition: display 0.3s ease-in-out 0s;
  padding-left: 10px;
}
#card-toc .toc-content ol {
  margin: 0;
  padding-left: 0.4rem;
}
#card-toc .toc-content olul {
  list-style: none;
}
#card-toc .toc-content > ol {
  padding-left: 0;
}
#card-toc .toc-content .toc-child {
  display: none;
}
#card-toc .toc-content .toc-child .toc-child {
  display: none;
}
#card-toc .toc-content .toc-child .toc-child.active {
  display: block;
}
#card-toc .toc-content .toc-item.active > .toc-child {
  display: block;
}
#card-toc .toc-content .toc-item.active .toc-link {
  opacity: 1;
}
#card-toc .toc-content .toc-link {
  transition: all 0.2s;
  line-height: 24px;
  padding: 8px;
  color: var(--efu-secondtext);
  min-height: 40px;
  display: flex;
  align-items: center;
}
#card-toc .toc-content .toc-link.active {
  background-color: var(--efu-card-bg);
  color: var(--efu-lighttext);
  font-weight: 700;
  font-size: 20px;
}
#card-toc .toc-content .toc-link:hover {
  background-color: var(--efu-main-op-light);
}
#card-toc .toc-content .toc-link:not(.active) span {
  opacity: 0.6;
  cursor: pointer;
  filter: blur(1px);
  transition: 0.3s;
}
.sticky_layout {
  position: sticky;
  top: 60px;
  transition: top 0s;
  display: flex;
  flex-direction: column;
  gap: var(--gap);
}
.card-recent-post {
  padding: 0.5rem;
}
.card-recent-post .aside-list .aside-list-item {
  padding: 2px 6px 8px 6px;
  border-radius: 12px;
  transition: 0.3s;
  margin: 4px 0;
  cursor: pointer;
  display: flex;
  align-items: flex-start;
}
.card-recent-post .aside-list .aside-list-item:hover {
  background: var(--efu-main);
  color: var(--efu-white);
  box-shadow: var(--efu-shadow-main);
}
.card-recent-post .aside-list .aside-list-item:hover .content a {
  color: var(--efu-white);
}
.card-recent-post .aside-list .aside-list-item .thumbnail {
  border-radius: 8px;
  border: var(--style-border);
  display: flex;
  align-items: center;
  overflow: hidden;
  width: 2.1em;
  height: 2.1em;
  margin-top: 4px;
}
.card-recent-post .aside-list .aside-list-item .thumbnail img {
  width: 140%;
  height: 140%;
  transition: all 0.6s ease;
  object-fit: cover;
}
.card-recent-post .aside-list .aside-list-item .content {
  flex: 1;
  padding-left: 10px;
  word-break: break-all;
  display: flex;
  flex-direction: column;
}
.card-recent-post .aside-list .aside-list-item .content .title {
  display: -webkit-box;
  -webkit-box-orient: vertical;
  font-weight: 700;
  margin: 4px 0;
  font-size: 95%;
  line-height: 1.3;
  -webkit-line-clamp: 2;
  overflow: hidden;
  text-overflow: ellipsis;
}
.card-recent-post .aside-list .aside-list-item .content .categories {
  font-size: 12px;
  font-weight: 700;
  opacity: 0.6;
  line-height: 1;
}
#footer {
  position: relative;
  background: linear-gradient(180deg, var(--efu-card-bg-none) 0, var(--efu-card-bg) 25%);
  display: flex;
  flex-direction: column;
  margin-top: 0.5rem;
}
@media screen and (max-width: 768px) {
  #footer {
    margin-top: 0;
  }
}
#footer:before {
  position: absolute;
  width: 100%;
  height: 100%;
  content: '';
  z-index: -1;
}
#footer #footer_deal {
  justify-content: center;
  display: flex;
  padding-top: 2rem;
  align-items: center;
}
@media screen and (max-width: 768px) {
  #footer #footer_deal {
    flex-wrap: wrap;
    flex-direction: row;
  }
}
#footer #footer_deal i {
  font-size: 0.8rem;
  line-height: 0.9rem;
  height: 0.9rem;
}
#footer #footer_deal .deal_link {
  display: flex;
  margin: 1rem 27px;
  color: var(--efu-card-bg);
  border-radius: 3rem;
  width: 32px;
  height: 32px;
  background: var(--efu-fontcolor);
  justify-content: center;
  align-items: center;
  transition: 0.3s;
}
#footer #footer_deal .deal_link:hover {
  color: var(--efu-white);
  background: var(--efu-main);
  transform: scale(1.1);
}
#footer #footer_deal .footer_mini_logo {
  width: 50px;
  height: 50px;
  margin: 0 1rem;
  cursor: pointer;
  transition: cubic-bezier(0, 0, 0, 1.29) 0.5s;
  user-select: none;
  border-radius: 50px;
  overflow: hidden;
}
@media screen and (max-width: 768px) {
  #footer #footer_deal .footer_mini_logo {
    display: none;
  }
}
#footer #footer_deal .footer_mini_logo:hover {
  transform: scale(1.2);
}
#footer #st-footer {
  display: flex;
  flex-direction: row;
  width: 100%;
  max-width: 1200px;
  justify-content: space-evenly;
  flex-wrap: wrap;
  margin: 1rem auto 3rem;
  padding: 0 1rem;
}
#footer #st-footer .footer-links {
  display: flex;
  flex-direction: column;
}
#footer #st-footer .footer-item {
  font-size: 0.8rem;
  line-height: 0.8rem;
  color: var(--efu-fontcolor);
  margin-right: auto;
  overflow: hidden;
  white-space: nowrap;
  text-overflow: ellipsis;
  max-width: 120px;
  cursor: pointer;
  padding: 8px;
  border-radius: 12px;
}
#footer #st-footer .footer-item:hover {
  color: var(--efu-theme);
  background: var(--efu-main-op-light);
}
[data-theme=dark] #footer #st-footer .footer-item:hover {
  background: var(--efu-theme-op);
}
#footer #st-footer .footer-group {
  min-width: 120px;
}
#footer #st-footer .footer-title-group {
  display: flex;
  align-items: center;
  margin: 0.5rem 0 0.7rem 8px;
}
#footer #st-footer .footer-title-group a {
  margin-left: 8px;
}
#footer #st-footer .footer-title-group a:hover i {
  color: var(--efu-main);
  opacity: 1;
}
#footer #st-footer .footer-title-group i {
  line-height: 1;
  color: var(--efu-secondtext);
  transition: 0.3s;
  font-size: 16px;
  opacity: 0.6;
}
#footer #st-footer .footer-title-group .footer-title {
  margin: 0;
}
#footer #st-footer .footer-title {
  color: var(--efu-secondtext);
  font-size: 0.8rem;
  margin-left: 8px;
}
#footer #st-footer .random-friends-btn {
  display: flex;
  margin-left: 8px;
}
#footer-bar {
  color: var(--efu-fontcolor);
  margin-top: 1rem;
  background: var(--efu-secondbg);
  display: flex;
  overflow: hidden;
  z-index: 1;
  transition: 0.3s;
  border-top: var(--style-border-always);
}
#footer-bar .footer-bar-links {
  display: flex;
  justify-content: space-between;
  max-width: 1400px;
  width: 100%;
  margin: 0 auto;
  flex-wrap: wrap;
  align-items: center;
  line-height: 1;
  padding: 1rem 1.5rem;
}
@media screen and (max-width: 768px) {
  #footer-bar .footer-bar-links {
    justify-content: center;
    gap: 8px;
  }
}
#footer-bar .footer-bar-left {
  display: flex;
  gap: 8px;
  flex-direction: column;
}
@media screen and (max-width: 768px) {
  #footer-bar .footer-bar-left {
    align-items: center;
  }
}
#footer-bar .footer-bar-left .copyright {
  display: flex;
  flex-direction: row;
  align-items: center;
}
#footer-bar .footer-bar-left .copyright .footer-bar-link {
  margin: 0;
}
#footer-bar .footer-bar-left .beian-group {
  display: flex;
  gap: 8px;
  flex-wrap: wrap;
}
@media screen and (max-width: 768px) {
  #footer-bar .footer-bar-left .beian-group {
    justify-content: center;
  }
}
#footer-bar .footer-bar-left .beian-group a:hover {
  background: 0 0;
  color: var(--efu-main);
}
#footer-bar .footer-bar-left .beian-group .footer-bar-link {
  font-size: 12px;
  font-weight: 400;
  color: var(--efu-secondtext);
  padding: 0;
  margin: 0;
  display: flex;
  align-items: center;
  gap: 4px;
}
#footer-bar .footer-bar-link {
  margin: 0 4px;
  color: var(--efu-fontcolor);
  font-size: 0.8rem;
  font-weight: 700;
  white-space: nowrap;
  padding: 8px;
  border-radius: 32px;
  line-height: 1;
  display: flex;
  align-items: center;
  gap: 0.5rem;
}
#footer-bar .footer-bar-link i {
  font-size: 14px;
}
#footer-bar .footer-bar-link img {
  height: 20px;
}
#footer-bar .footer-bar-link:hover {
  color: var(--efu-theme);
  background: var(--efu-main-op);
}
#footer-bar .footer-bar-right {
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
  align-items: center;
}
#footer-bar > div > div.footer-bar-left > span {
  margin-right: 1rem;
}
#page-header {
  position: relative;
  width: 100%;
  transition: all 0.5s ease 0s;
  display: flex;
  justify-content: center;
}
#page-header.not-top-img {
  height: 60px;
  background: 0 center;
}
#page-header.not-top-img #nav {
  transition: 0.3s;
  background: linear-gradient(to bottom, rgba(255,255,255,0.3), var(--efu-none));
}
#page-header.not-top-img #nav a {
  color: var(--efu-fontcolor);
}
#page-header.not-top-img #nav a:hover {
  color: var(--efu-nav-hover-text);
}
#page-header:not(.nav-fixed) #nav {
  background: var(--efu-none);
  transition: 0.3s;
}
@media screen and (max-width: 768px) {
  #page-header:not(.nav-fixed) #nav {
    transition: 0s;
  }
}
.post #page-header:not(.nav-fixed) #nav #nav-right .nav-button .console_switchbutton label i {
  background: var(--efu-white);
}
#page-header #nav {
  z-index: 100;
  box-shadow: none;
  transition: 0.3s;
  display: flex;
  justify-content: center;
  user-select: none;
}
@media screen and (max-width: 768px) {
  #page-header #nav {
    transition: 0s;
  }
}
@media screen and (max-width: 1400px) {
  #page-header #nav {
    padding: 0;
  }
}
#page-header #nav a:hover span.solitude {
  opacity: 0;
}
@media screen and (max-width: 768px) {
  #page-header #nav a:hover span.solitude {
    opacity: 1;
  }
}
#page-header #nav #nav-group {
  max-width: 1400px;
  width: 100%;
  display: flex;
  position: relative;
  padding: 0 1.5rem;
  align-items: center;
}
@media screen and (max-width: 768px) {
  #page-header #nav #nav-group {
    width: 100%;
    display: flex;
    position: relative;
    padding: 0 12px;
  }
}
#page-header #nav #nav-right {
  position: absolute;
  right: 0;
  z-index: 102;
  display: flex;
  flex-direction: row;
  align-items: center;
  margin-right: 1.5rem;
  overflow: hidden;
  padding: 4px;
  gap: 6px;
  border: var(--style-border);
  border-color: var(--efu-none);
  border-radius: 99px;
  transition: box-shadow 0.3s, border-color 0.3s, backdrop-filter 0.3s, background-color 0.3s, width 0.3s, max-width 0.3s, height 0.3s, max-height 0.3s, padding 0.3s, margin 0.3s;
}
@media screen and (min-width: 768px) {
  #page-header #nav #nav-right::before {
    content: '';
    position: absolute;
    inset: 0;
    border-radius: inherit;
    background: linear-gradient(to bottom, var(--efu-maskbg), var(--efu-maskbgdeep));
    opacity: 0;
    transition: opacity 0.3s;
    pointer-events: none;
  }
  #page-header #nav #nav-right > * {
    position: relative;
    z-index: 1;
  }
}
@media screen and (max-width: 768px) {
  #page-header #nav #nav-right {
    margin-right: 12px;
  }
}
#page-header #nav #nav-right div {
  padding: 0;
  margin-left: 0;
}
#page-header #nav #nav-right .nav-button {
  margin-left: 0;
  cursor: pointer;
}
#page-header #nav #nav-right .nav-button a {
  height: 35px;
  width: 35px;
  display: flex;
  align-items: center;
  justify-content: center;
  border-radius: 40px;
}
#page-header #nav #nav-right .nav-button a i {
  font-size: 22px;
  line-height: 1;
}
#page-header #nav #nav-right .nav-button a.totopbtn {
  width: 30px;
  height: 30px;
  border-radius: 40px;
  background: var(--efu-fontcolor);
  color: var(--efu-card-bg);
  position: absolute;
  top: 2px;
  right: 2px;
  transition: 0.3s;
}
#page-header #nav #nav-right .nav-button a.console_switchbutton {
  padding: 10px 7.5px;
}
#page-header #nav #nav-right .nav-button a.console_switchbutton:hover label i {
  background: var(--efu-card-bg);
}
)css"
R"css(#page-header #nav #nav-right .nav-button a.console_switchbutton:hover label .left {
  width: 0.5rem;
  height: 0.3rem;
}
#page-header #nav #nav-right .nav-button a.console_switchbutton:hover label .center {
  width: 0.5rem;
  height: 0.3rem;
}
#page-header #nav #nav-right .nav-button a.console_switchbutton:hover label .right {
  width: 0.3rem;
  height: 100%;
}
#page-header #nav #nav-right .nav-button a.console_switchbutton label {
  display: flex;
  position: relative;
  width: 100%;
  height: 100%;
  cursor: pointer;
}
#page-header #nav #nav-right .nav-button a.console_switchbutton label i {
  transition: all 0.3s;
  position: absolute;
  border-radius: 12px;
  background: var(--efu-fontcolor);
}
#page-header #nav #nav-right .nav-button a.console_switchbutton label i.left {
  top: 0;
  width: 100%;
  height: 0.3rem;
}
#page-header #nav #nav-right .nav-button a.console_switchbutton label i.center {
  bottom: 0;
  width: 0.3rem;
  height: 0.3rem;
}
#page-header #nav #nav-right .nav-button a.console_switchbutton label i.right {
  right: 0;
  bottom: 0;
  width: 0.5rem;
  height: 0.3rem;
}
#page-header.nav-fixed #nav {
  position: fixed;
  top: 0;
  transition: 0.3s;
  box-shadow: none;
  background: var(--efu-none);
  outline: 1px solid var(--efu-none);
}
#page-header.nav-fixed #nav #blog_name {
  box-shadow: var(--efu-shadow-border);
  -webkit-backdrop-filter: blur(20px);
  backdrop-filter: blur(20px);
}
#page-header.nav-fixed #nav #nav-right {
  box-shadow: var(--efu-shadow-glass);
  -webkit-backdrop-filter: blur(20px);
  backdrop-filter: blur(20px);
}
#page-header.nav-fixed #nav #nav-right::before {
  opacity: 1;
}
[data-theme="dark"] #page-header.nav-fixed #nav #nav-right {
  border-color: var(--efu-none);
  box-shadow: var(--efu-shadow-glass-inset);
}
#page-header.nav-fixed #nav #blog_name {
  background: linear-gradient(to bottom, var(--efu-maskbg), var(--efu-maskbgdeep));
}
[data-theme="dark"] #page-header.nav-fixed #nav #blog_name {
  box-shadow: var(--efu-shadow-glass-inset);
}
@media screen and (min-width: 900px) {
  #page-header.nav-fixed #nav #menus {
    z-index: 100;
  }
}
#page-header.nav-fixed #nav #menus > div.menus_items {
  transition: top 0.3s, transform 0.3s, opacity 0.3s, box-shadow 0.3s, backdrop-filter 0.3s, background-color 0.3s;
  height: 44px;
  margin: auto 0;
}
#page-header.nav-fixed #nav #menus[style*="padding-right: 300px;"] .menus_items {
  transform: translateX(-150px);
}
@media screen and (min-width: 900px) {
  #page-header.nav-fixed #nav #page-name {
    z-index: 101;
    top: 8px;
    transform: scale(1);
    opacity: 1;
    max-width: calc(100dvw - 420px);
    pointer-events: auto;
    border-radius: 99px;
    box-shadow: var(--efu-shadow-glass);
    -webkit-backdrop-filter: blur(20px);
    backdrop-filter: blur(20px);
  }
  [data-theme="dark"] #page-header.nav-fixed #nav #page-name {
    box-shadow: var(--efu-shadow-glass-inset);
  }
  #page-header.nav-fixed #nav #page-name::before {
    opacity: 1;
  }
}
@media screen and (min-width: 900px) {
  #page-header.nav-fixed #nav #page-name-text {
    display: inline;
    opacity: 1;
    transition: 0.3s;
    line-height: 1;
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }
}
@media screen and (min-width: 900px) {
  #page-header.nav-fixed #nav #page-name-text:hover:after {
    opacity: 1;
    line-height: 36px;
  }
}
@media screen and (min-width: 900px) {
  #page-header.nav-fixed #nav div.menus_items {
    transition: 0.15s;
    position: relative;
    top: -60px;
    transform: scale(0);
    opacity: 0;
  }
}
@media screen and (min-width: 900px) {
  #page-header.nav-fixed.nav-visible #nav #page-name {
    z-index: 100;
    top: 60px;
    transform: scale(0);
    opacity: 0;
    pointer-events: none;
    transition: 0.15s;
  }
}
@media screen and (min-width: 900px) {
  #page-header.nav-fixed.nav-visible #nav #page-name-text {
    display: inline;
    transition: 0.15s;
  }
}
@media screen and (min-width: 900px) {
  #page-header.nav-fixed.nav-visible #nav div.menus_items {
    opacity: 1;
    transition: 0.15s;
    position: relative;
    top: 0;
    transform: scale(1);
    border-radius: 99px;
    box-shadow: var(--efu-shadow-glass);
    -webkit-backdrop-filter: blur(20px);
    backdrop-filter: blur(20px);
    background: linear-gradient(to bottom, var(--efu-maskbg), var(--efu-maskbgdeep));
  }
}
@media screen and (min-width: 900px) {
  #page-header.nav-fixed.nav-visible #nav #menus {
    z-index: 101;
  }
}
#nav {
  padding: 0;
  position: absolute;
  top: 0;
  z-index: 10;
  display: flex;
  flex-wrap: wrap;
  -webkit-box-align: center;
  align-items: center;
  width: 100%;
  height: 60px;
  font-size: 1.3em;
  opacity: 0;
  transition: all 0.5s ease 0s;
  outline: 1px solid var(--efu-none);
  justify-content: space-between;
}
@media screen and (max-width: 768px) {
  #nav {
    padding: 0;
  }
}
#nav.show {
  top: 0;
  transition: 0.2s;
  position: fixed;
  opacity: 1;
  filter: none;
}
#nav #toggle-menu {
  display: none;
  padding: 0;
  vertical-align: top;
  width: 35px;
  height: 35px;
}
@media screen and (max-width: 768px) {
  #nav #toggle-menu {
    display: inline-block;
  }
  #nav #toggle-menu .site-page {
    width: 35px;
    height: 35px;
    padding: 0;
    display: flex;
    align-items: center;
    justify-content: center;
    border-radius: 40px;
  }
}
#nav #toggle-menu:hover {
  color: var(--efu-white);
}
#nav #site-name {
  padding: 0;
  transition: 0.3s;
  display: flex;
  height: 35px;
  min-width: 50px;
  justify-content: center;
  align-items: center;
  border-radius: 40px;
  cursor: pointer;
}
@media (hover: hover) {
  #nav #site-name:hover i,
  #nav #site-name:hover span,
  #nav #site-name:hover img {
    color: var(--efu-nav-hover-text);
    transition: 0.3s;
  }
}
@media screen and (min-width: 900px) {
  #nav #site-name:hover i,
  #nav #site-name:hover span,
  #nav #site-name:hover img {
    opacity: 0;
  }
}
@media screen and (min-width: 900px) {
  #nav #site-name:hover i.fas.fa-home {
    opacity: 1;
  }
}
#nav #site-name i.fas.fa-home {
  opacity: 0;
  position: absolute;
  display: flex;
  z-index: 1;
  align-items: center;
  justify-content: center;
  font-size: 22px;
  line-height: 1;
  color: var(--efu-nav-hover-text);
}
#nav #site-name span.title {
  letter-spacing: normal;
  font-size: 1rem;
  font-weight: 700;
  padding: 0 5px;
  line-height: 2rem;
}
@media screen and (max-width: 768px) {
  #nav #site-name span.title {
    padding-left: 8px;
  }
}
#nav #blog_name {
  flex-wrap: nowrap;
  height: 44px;
  display: flex;
  align-items: center;
  z-index: 102;
  position: absolute;
  left: 1.5rem;
  padding: 2px 6px;
  border: var(--style-border-always);
  border-color: var(--efu-none);
  border-radius: 99px;
  transition: box-shadow 0.3s, border-color 0.3s, backdrop-filter 0.3s, background-color 0.3s, width 0.3s, max-width 0.3s, height 0.3s, max-height 0.3s, padding 0.3s, margin 0.3s;
}
@media screen and (max-width: 768px) {
  #nav #blog_name {
    left: 12px;
    padding: 0;
  }
}
#nav a {
  transition: 0.3s;
  color: var(--efu-white);
  padding: 0.3rem 0.4rem 0;
  border-radius: 8px;
}
#nav a:hover {
  background: var(--efu-white-op);
  transition: 0.3s;
  color: var(--efu-white);
}
@media screen and (max-width: 768px) {
  #nav a:hover {
    background: var(--efu-none);
    box-shadow: none;
    transition: 0.3s;
    color: var(--efu-fontcolor);
  }
}
#nav #menus {
  display: flex;
  justify-content: center;
  width: 100%;
  position: absolute;
  height: 60px;
  left: 0;
  margin: 0;
  transform: translateZ(0);
}
@media screen and (max-width: 768px) {
  #nav #menus {
    display: none;
  }
}
#nav .menus_items {
  position: relative;
  width: fit-content;
  text-align: center;
  left: 0;
  right: 0;
  top: 0;
  display: flex;
  flex-direction: row;
  justify-content: center;
  gap: 8px;
  padding: 0 4px;
  height: 44px;
  margin: auto 0;
  border-radius: 99px;
  box-sizing: border-box;
  transform: scale(1);
  opacity: 1;
  transition: top 0.5s, transform 0.5s, opacity 0.5s, box-shadow 0.5s, backdrop-filter 0.5s, background-color 0.5s;
}
#nav .menus_items .menus_item {
  padding: 0;
  display: flex;
  flex-direction: column;
  align-items: center;
  margin: auto;
  position: relative;
}
#nav .menus_items .menus_item .menus_item_child {
  padding: 6px 3.5px;
  border-radius: 100px;
  background-color: var(--efu-maskbgdeep);
  box-shadow: var(--efu-shadow-black);
  border: var(--style-border);
  transition: 0.3s;
  -webkit-backdrop-filter: none;
  backdrop-filter: none;
  top: 35px;
  position: absolute;
  margin-top: 8px;
  white-space: nowrap;
  opacity: 0;
  pointer-events: none;
  transform: translateY(-10px) scale(0.8);
}
#nav .menus_items .menus_item .menus_item_child li {
  display: inline-flex;
  list-style: none;
  border-radius: 5px;
  margin: 0 4px;
}
#page-header #nav .menus_items .menus_item .menus_item_child li a {
  letter-spacing: 0;
  display: flex;
  align-items: center;
  border-radius: 100px;
  padding: 0.3rem 0.8rem;
  width: 100%;
  color: var(--efu-fontcolor);
}
#page-header #nav .menus_items .menus_item .menus_item_child li a:hover {
  background: var(--efu-lighttext);
  color: var(--efu-nav-hover-text);
  box-shadow: var(--efu-shadow-main);
  margin: 0 auto;
  transform: scale(1);
  padding: 0.3rem 1rem;
}
#nav .menus_items .menus_item .menus_item_child::before {
  position: absolute;
  top: -8px;
  left: 0;
  width: 100%;
  height: 20px;
  content: "";
}
#nav .menus_items .menus_item .menus_item_child:before {
  top: -10px;
}
#nav .menus_items .menus_item:first-child .menus_item_child::after {
  position: absolute;
  top: -60px;
  left: 0;
  width: 50%;
  height: 60px;
  content: "";
}
#nav .menus_items .menus_item:last-child .menus_item_child::after {
  position: absolute;
  top: -60px;
  right: 0;
  width: 50%;
  height: 60px;
  content: "";
}
#nav .menus_items .menus_item:hover > .site-page {
  background: var(--efu-main);
  color: var(--efu-nav-hover-text);
  box-shadow: var(--efu-shadow-main);
}
#nav .menus_items .menus_item:hover .menus_item_child {
  display: block;
  border: var(--style-border-hover);
  box-shadow: var(--efu-shadow-main);
  opacity: 1;
  pointer-events: all;
  transform: translateY(0) scale(1);
  -webkit-backdrop-filter: blur(20px);
  backdrop-filter: blur(20px);
}
#nav #search-button {
  display: inline;
  padding: 0 0.4rem;
}
#nav .site-page {
  position: relative;
  padding-bottom: 0.3rem;
  font-size: 0.78em;
  cursor: pointer;
}
@media screen and (min-width: 900px) {
  #nav .back-home-button:hover {
    box-shadow: var(--efu-shadow-main);
    cursor: pointer;
  }
}
@media screen and (min-width: 900px) {
  #nav #page-name-text {
    display: inline;
    font-weight: 700;
    padding: 4px 8px;
    opacity: 0;
    transition: 0.1s;
    text-overflow: ellipsis;
    overflow: hidden;
    white-space: nowrap;
    position: relative;
    text-align: center;
    cursor: pointer;
    top: 0;
    font-size: 0.9rem;
    animation-timing-function: ease-in;
    -webkit-animation-timing-function: ease-in;
  }
}
@media screen and (min-width: 900px) {
  #nav #page-name-text:hover {
    color: var(--efu-lighttext) !important;
    background: var(--efu-none);
    box-shadow: none;
  }
}
@media screen and (max-width: 899px) {
  #nav #page-name-mask {
    display: none !important;
  }
}
#nav-totop {
  position: relative;
  width: 35px;
  height: 35px;
  display: flex;
  opacity: 0;
  border-radius: 40px;
  transition: all 0.3s ease-in-out;
  align-items: center;
}
#nav-totop .totopbtn {
  padding: 0;
}
#nav-totop .totopbtn i {
  position: absolute;
  top: 0;
  left: 0;
  width: 100%;
  height: 100%;
  display: flex;
  align-items: center;
  justify-content: center;
  font-size: 14px !important;
  opacity: 0;
  margin: 0;
  padding: 0;
}
#nav-totop:hover .totopbtn {
  background: var(--efu-lighttext);
}
#nav-totop:hover .totopbtn i {
  opacity: 1;
  color: var(--efu-card-bg);
  transition: 0.3s;
}
#nav-totop:hover #percent {
  opacity: 0;
  font-weight: 700;
}
#nav-totop #percent {
  font-size: 12px;
  border-radius: 35px;
  display: flex;
  justify-content: center;
  align-items: center;
  transition: 0.3s;
  white-space: nowrap;
}
.nav-fixed #nav-totop #percent,
.page #nav-totop #percent {
  font-size: 12px;
  border-radius: 35px;
  display: flex;
  justify-content: center;
  align-items: center;
  transition: 0.3s;
  white-space: nowrap;
}
[data-theme='dark'] #page-header #nav #nav-right #nav-totop a.totopbtn {
  --glass-radial-start: var(--efu-main);
  --glass-radial-middle: color-mix(in srgb, var(--efu-main) 80%, transparent);
  --glass-radial-end: transparent;
  background: radial-gradient(ellipse at 50% 110%, var(--glass-radial-start) 33%, var(--glass-radial-middle) 66%, var(--glass-radial-end) 100%);
}
[data-theme='dark'] #page-header #nav #nav-right #nav-totop:hover a.totopbtn {
  background: radial-gradient(ellipse at 50% 110%, var(--glass-radial-start) 33%, var(--glass-radial-middle) 90%, var(--glass-radial-end) 100%);
}
.back-home-button {
  display: flex;
  width: 35px;
  height: 35px;
  padding: 0 !important;
  align-items: center;
  justify-content: center;
  margin-right: 4px;
  transition: 0.3s;
  border-radius: 40px;
}
@media screen and (min-width: 768px) {
  .back-home-button {
    position: relative;
  }
}
@media screen and (max-width: 768px) {
  .back-home-button {
    display: none;
  }
}
.back-home-button i {
  font-size: 20px;
}
.back-home-button:hover {
  background: var(--efu-main);
  color: var(--efu-nav-hover-text);
}
.back-home-button:hover .back-menu-list-groups {
  display: flex;
  opacity: 1;
  top: 55px;
  pointer-events: auto;
  left: 1.5rem;
  transform: scale(1);
}
@media screen and (min-width: 768px) {
  .back-home-button:hover .back-menu-list-groups {
    left: 0;
  }
}
@media screen and (max-width: 768px) {
  .back-home-button:hover .back-menu-list-groups {
    padding-bottom: 8px;
)css"
R"css(    box-shadow: var(--efu-shadow-border);
    left: 0;
  }
}
.back-home-button .back-menu-list-group {
  display: flex;
  flex-direction: column;
}
.back-home-button .back-menu-list-group .back-menu-list-title {
  margin: 8px 0 0 16px;
  transition: 0.3s;
}
.back-home-button .back-menu-list-group:hover .back-menu-list-title {
  color: var(--efu-lighttext);
}
.back-home-button .back-menu-list-groups {
  position: absolute;
  top: 45px;
  transform: scale(0.8);
  transform-origin: top left;
  left: 1.5rem;
  background-color: var(--efu-maskbgdeep);
  border-radius: 12px;
  border: var(--style-border);
  flex-direction: column;
  font-size: 12px;
  color: var(--efu-secondtext);
  box-shadow: var(--efu-shadow-border);
  transition: 0.3s;
  opacity: 0;
  pointer-events: none;
  backdrop-filter: blur(20px);
  -webkit-backdrop-filter: blur(20px);
}
@media screen and (min-width: 768px) {
  .back-home-button .back-menu-list-groups {
    left: 0;
    background-color: var(--efu-card-bg);
    backdrop-filter: none;
    -webkit-backdrop-filter: none;
  }
}
@media screen and (max-width: 768px) {
  .back-home-button .back-menu-list-groups {
    left: 0;
  }
}
.back-home-button .back-menu-list-groups:hover {
  border: var(--style-border-hover);
}
.back-home-button .back-menu-list .back-menu-item {
  width: 150px;
}
@media screen and (min-width: 768px) {
  .back-home-button .back-menu-list .back-menu-item {
    gap: 8px;
  }
  .back-home-button .back-menu-list .back-menu-item .back-menu-item-text {
    margin-left: 0;
  }
}
.nav-fixed #nav a {
  color: var(--efu-fontcolor);
  transition: 0.3s;
}
.nav-fixed #nav a:hover {
  background: var(--efu-lighttext);
  color: var(--efu-nav-hover-text);
  transition: 0.3s;
}
@media screen and (min-width: 900px) {
  .nav-fixed #nav #site-name:hover {
    background: var(--efu-lighttext);
  }
}
.nav-fixed #nav .back-home-button {
  color: var(--efu-fontcolor);
}
.nav-fixed #nav .back-home-button:hover {
  background: var(--efu-lighttext);
  color: var(--efu-nav-hover-text);
}
.nav-fixed #nav .menus_item:hover >,
.nav-fixed #nav .menus_item:hover a.site-page {
  background-color: var(--efu-lighttext);
}
@media screen and (min-width: 768px) {
  .nav-fixed #nav .menus_item:hover >,
  .nav-fixed #nav .menus_item:hover a.site-page {
    background-color: var(--efu-main);
  }
}
.post .post-bg .back-home-button {
  color: var(--efu-white);
}
.post .post-bg .back-home-button:hover {
  background: var(--efu-white-op);
  color: var(--efu-white);
  cursor: pointer;
}
.post #page-header #nav .menus_item_child .site-page.child:hover {
  color: var(--efu-card-bg);
}
@media screen and (min-width: 900px) {
  .post #nav #site-name:hover {
    align-items: center;
  }
}
.post #nav #site-name i.fas.fa-home {
  color: var(--efu-white);
}
.post .nav-fixed #nav #site-name i.fas.fa-home {
  color: var(--efu-card-bg);
}
@media screen and (min-width: 900px) {
  .post .not-top-img #nav a:hover {
    background: var(--efu-lighttext);
  }
}
.back-menu-list {
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
  width: 340px;
  justify-content: space-between;
}
.back-menu-list::before {
  position: absolute;
  top: -15px;
  left: 0;
  width: 100%;
  height: 20px;
  content: '';
}
.back-menu-item {
  display: flex;
  align-items: center;
  margin: 4px 8px;
  padding: 4px 8px;
}
#nav .back-menu-item {
  padding: 4px 8px;
}
#nav .back-menu-item:hover {
  background: var(--efu-lighttext);
}
.back-menu-item:hover {
  background: var(--efu-lighttext);
}
.back-menu-item:hover .back-menu-item-text {
  color: var(--efu-nav-hover-text);
}
.back-menu-item .back-menu-item-icon {
  width: 24px;
  height: 24px;
  border-radius: 8px;
  background: var(--efu-none);
}
.back-menu-item .back-menu-item-text {
  font-size: 16px;
  transition: 0.3s;
  margin-left: 0.5rem;
  color: var(--efu-fontcolor);
}
@media screen and (max-width: 768px) {
  .back-menu-item .back-menu-item-text {
    font-size: 14px;
  }
}
.page #nav a:hover {
  color: var(--efu-nav-hover-text);
  background: var(--efu-main);
  transition: 0.3s;
  box-shadow: var(--efu-shadow-main);
}
.page #nav #site-name:hover i {
  color: var(--efu-nav-hover-text);
}
@media screen and (min-width: 768px) {
  .page .menus_item:hover > a.site-page {
    color: var(--efu-nav-hover-text) !important;
    background: var(--efu-main);
    box-shadow: var(--efu-shadow-main);
  }
}
#menus > div.menus_items > div > a {
  max-width: 10rem;
  padding-left: 12px;
  padding-right: 12px;
  font-weight: 700;
  padding-top: 0;
  padding-bottom: 0;
  height: 35px;
  line-height: 35px;
  border-radius: 40px;
  letter-spacing: 0;
}
#menus > div.menus_items > div > a > span {
  display: block;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
@media screen and (min-width: 900px) {
  #page-name {
    align-items: center;
    display: flex;
    border-radius: 12px;
    height: 44px;
    position: absolute;
    top: 62px;
    left: 0;
    right: 0;
    margin: auto;
    justify-content: center;
    animation-timing-function: ease-out;
    transform: scale(1.1);
    width: fit-content;
    padding: 0 12px;
    opacity: 0;
    pointer-events: none;
    transition: top 0.3s, transform 0.3s, opacity 0.3s, box-shadow 0.3s, border-color 0.3s, backdrop-filter 0.3s;
  }
  #page-name::before {
    content: "";
    position: absolute;
    inset: 0;
    border-radius: inherit;
    background: linear-gradient(to bottom, var(--efu-maskbg), var(--efu-maskbgdeep));
    opacity: 0;
    transition: opacity 0.3s;
    pointer-events: none;
  }
  #page-name > * {
    position: relative;
    z-index: 1;
  }
}
@media screen and (min-width: 900px) {
  #page-name-mask {
    width: 100%;
    height: 60px;
    position: absolute;
    left: 0;
    pointer-events: none;
  }
}
@media screen and (min-width: 900px) {
  #page-header.nav-fixed #menus > .menus_items:hover,
  #page-header.nav-fixed #page-name:hover {
    transform: scale(1.05);
  }
}
@media screen and (max-width: 768px) {
  #nav-console {
    display: none;
  }
}
span.tags-punctuation {
  display: flex;
  align-items: center;
}
#pagination:not(.pagination-post) {
  width: 100%;
  overflow: visible;
}
#pagination:not(.pagination-post) .pagination {
  position: relative;
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 8px;
  text-align: center;
}
#pagination:not(.pagination-post) .page-number:focus-visible,
#pagination:not(.pagination-post) #toPageText:focus-visible {
  outline: 2px solid var(--efu-theme);
  outline-offset: 2px;
}
@media screen and (min-width: 769px) {
  #pagination:not(.pagination-post) .page-number {
    display: block;
    flex: 0 0 40px;
    width: 40px;
    min-width: 40px;
    height: 40px;
    margin: 0;
    padding: 0;
    color: var(--efu-fontcolor);
    line-height: 38px;
    background: var(--efu-card-bg);
    border: var(--style-border);
    border-radius: 99px;
    box-shadow: var(--efu-shadow-border);
    cursor: pointer;
    transition: 0.3s;
  }
  #pagination:not(.pagination-post) .page-number:hover {
    color: var(--efu-theme);
    border-color: var(--efu-theme);
    box-shadow: var(--efu-shadow-main);
  }
  #pagination:not(.pagination-post) .page-number.current {
    color: var(--efu-nav-hover-text);
    background: var(--efu-theme);
    border-color: var(--efu-theme);
    box-shadow: var(--efu-shadow-theme);
    cursor: default;
  }
  #pagination:not(.pagination-post) .page-number.current:hover {
    color: var(--efu-nav-hover-text);
    background: var(--efu-theme);
    border-color: var(--efu-theme);
    box-shadow: var(--efu-shadow-theme);
  }
  #pagination:not(.pagination-post) .toPageGroup {
    position: relative;
    display: flex;
    flex: 0 0 40px;
    width: 40px;
    height: 40px;
    margin: 0;
  }
  #pagination:not(.pagination-post) .toPageGroup input {
    width: 40px;
    height: 40px;
    padding-left: 12px;
    color: var(--efu-fontcolor);
    font-size: 16px;
    background: var(--efu-secondbg);
    border: var(--style-border-always);
    border-radius: 99px;
    outline: none;
    transition: 0.3s;
  }
  #pagination:not(.pagination-post) .toPageGroup input:focus {
    width: 100px;
    border-color: var(--efu-theme);
  }
  #pagination:not(.pagination-post) .toPageGroup:hover input {
    width: 100px;
    border-color: var(--efu-theme);
  }
  #pagination:not(.pagination-post) .toPageGroup a#toPageButton {
    position: absolute;
    top: 0;
    right: 0;
    display: flex;
    align-items: center;
    justify-content: center;
    width: 40px;
    height: 40px;
    color: var(--efu-fontcolor);
    background: var(--efu-card-bg);
    border: var(--style-border-always);
    border-radius: 99px;
    cursor: text;
    pointer-events: none;
    transition: 0.3s;
  }
  #pagination:not(.pagination-post) .toPageGroup:hover a#toPageButton,
  #pagination:not(.pagination-post) .toPageGroup:focus-within a#toPageButton {
    top: 5px;
    right: 4px;
    width: 30px;
    height: 30px;
    background: var(--efu-card-bg);
    border-color: transparent;
    border-radius: 99px;
    opacity: 0.2;
  }
}
@media screen and (max-width: 768px) {
  #pagination:not(.pagination-post) {
    margin: 0;
  }
  #pagination:not(.pagination-post) .pagination {
    gap: 10px;
    margin: 0;
  }
  #pagination:not(.pagination-post) .page-number,
  #pagination:not(.pagination-post) .toPageGroup {
    display: none;
  }
}
.recent-post-item {
  box-shadow: var(--efu-shadow-light2black);
  display: flex;
  align-items: center;
  animation: slide-in 0.6s 0.4s backwards;
  transition: all 0.3s ease 0s;
  overflow: hidden;
  height: fit-content;
  background: var(--efu-card-bg);
  border-radius: 12px;
  cursor: pointer;
  border: var(--style-border);
}
@media screen and (max-width: 1300px) {
  .recent-post-item {
    margin-bottom: 0.5rem;
  }
}
@media screen and (max-width: 768px) {
  .recent-post-item {
    border-radius: 12px;
    border: var(--style-border-always);
    box-shadow: var(--efu-shadow-border);
    display: block;
    position: relative;
    clip-path: inset(0 0 0 0 round 12px);
  }
}
.recent-post-item:hover {
  box-shadow: var(--efu-shadow-main);
  border: var(--style-border-hover);
}
.recent-post-item:hover .post_cover img.post_bg {
  transform: scale(1.03);
  transition: 0.3s ease-in-out;
  filter: brightness(0.85);
}
.recent-post-item:hover .recent-post-info-top .article-title {
  color: var(--efu-theme);
}
.recent-post-item .post_cover {
  position: relative;
  transition: 1s;
  width: 100%;
  overflow: hidden;
  height: 100%;
}
@media screen and (min-width: 1300px) {
  .recent-post-item .post_cover {
    height: 225px;
  }
}
@media screen and (max-width: 1300px) {
  .recent-post-item .post_cover {
    width: 75%;
    display: flex;
    height: 220px;
  }
}
@media screen and (max-width: 768px) {
  .recent-post-item .post_cover {
    width: 100%;
    height: 170px;
    border-radius: 5px 8px 0 0;
  }
}
.recent-post-item .post_cover a {
  min-width: 100%;
  min-height: 100%;
}
.recent-post-item .post_cover img.post_bg {
  width: 100%;
  height: 100%;
  transition: all 0.6s ease 0s;
  object-fit: cover;
}
@media screen and (max-width: 1300px) {
  .recent-post-item .post_cover img.post_bg {
    min-width: 100%;
    -webkit-backface-visibility: hidden;
    -webkit-transform-style: preserve-3d;
    min-height: 100%;
    user-select: none;
  }
}
@media screen and (max-width: 768px) {
  .recent-post-item .post_cover img.post_bg {
    border-radius: 12px 12px 0 0;
  }
}
.recent-post-item > .recent-post-info {
  height: 100%;
  width: 100%;
  padding: 18px 32px 18px 32px;
  cursor: pointer;
  position: relative;
  display: flex;
  overflow: hidden;
  flex-direction: column;
  gap: 16px;
  justify-content: space-between;
}
@media screen and (min-width: 1300px) {
  .recent-post-item > .recent-post-info {
    min-height: 165px;
  }
}
.recent-post-item > .recent-post-info span.tags-punctuation {
  transition: 0.3s;
}
.recent-post-item > .recent-post-info span.tags-punctuation:hover {
  color: var(--efu-main);
}
.recent-post-item > .recent-post-info .recent-post-info-top {
  position: relative;
  transition: 0.3s;
  width: 100%;
}
.recent-post-item > .recent-post-info .recent-post-info-top .article-title {
  line-height: 30px;
  margin-top: 0;
  font-weight: 700;
  margin-bottom: 0;
  width: 100%;
  transition: 0.3s;
  font-size: 1rem;
  -webkit-line-clamp: 2;
  display: -webkit-box;
  overflow: hidden;
  -webkit-box-orient: vertical;
}
.recent-post-item > .recent-post-info .recent-post-info-top .recent-post-info-top-tips {
  display: flex;
  user-select: none;
}
.recent-post-item > .recent-post-info .recent-post-info-top .recent-post-info-top-tips .original {
  display: flex;
  color: var(--efu-secondtext);
  font-size: 0.5rem;
  position: relative;
  margin-right: 8px;
}
.recent-post-item > .recent-post-info .recent-post-info-top .recent-post-info-top-tips .unvisited-post {
  display: flex;
  color: var(--efu-secondtext);
  font-size: 0.5rem;
  position: relative;
}
.recent-post-item > .recent-post-info .recent-post-info-top .recent-post-info-top-tips .unvisited-post:visited {
  color: var(--efu-card-bg);
}
.article-meta-wrap {
  color: var(--efu-fontcolor);
  font-size: 0.7rem;
  user-select: none;
  position: relative;
  transition: 0.3s;
  display: flex;
  flex-direction: row;
  flex-wrap: nowrap;
  justify-content: space-between;
  width: 100%;
  left: 0;
  white-space: nowrap;
}
.article-meta-wrap > .article-meta {
  margin: 0 8px 0 0;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  display: flex;
}
.article-meta-wrap > .article-meta > .article-meta__tags {
  margin-right: 8px;
  padding: 0 0.2rem 0 0;
  color: var(--efu-fontcolor);
}
.article-meta-wrap > .post-meta-date {
  right: 0;
  text-align: right;
}
.article-meta-wrap > .post-meta-date i {
  display: none;
}
.article-meta-wrap a:hover {
  background-color: var(--efu-none);
  color: var(--efu-lighttext);
)css"
R"css(  cursor: pointer;
  border-radius: 4px;
}
.article-meta-wrap i {
  margin: 0 0.4rem 0 0;
}
#recent-posts {
  position: relative;
}
@media screen and (min-width: 1300px) {
  #recent-posts {
    display: flex;
    flex-wrap: wrap;
    gap: 0.5rem;
    transition: width 0.3s;
  }
}
@media screen and (max-width: 768px) {
  #recent-posts {
    padding: 0 1rem;
  }
}
@media screen and (min-width: 1300px) {
  #recent-posts > .recent-post-item {
    flex-direction: column;
    width: 100%;
    flex: 1 1 40%;
    max-width: 50%;
    box-shadow: var(--efu-shadow-border);
  }
}
#home_top {
  width: 100%;
}
.layout#content-inner.layout--home {
  flex-direction: column;
  align-items: stretch;
  gap: 0.5rem;
  margin-top: 0;
}
.layout#content-inner.layout--home > .home-category-bar {
  width: 100%;
  max-width: 100%;
  align-self: stretch;
  flex-shrink: 0;
  animation: slide-in 0.6s 0.3s backwards;
}
.home-layout-row {
  display: flex;
  width: 100%;
}
.home-layout-row > #home {
  width: calc(100% - 300px);
}
@media screen and (max-width: 1200px) {
  .home-layout-row > #home {
    width: 100%;
  }
}
@media screen and (max-width: 1200px) {
  .home-layout-row {
    display: block;
  }
}
@media (max-width: 768px) {
  .layout#content-inner.layout--home {
    padding: 0;
    gap: 0.5rem;
  }
}
#home_center {
  max-width: 1400px;
  width: 100%;
  margin: 0.5rem auto;
  padding: 0 30px;
  user-select: none;
}
.home-center-content {
  width: 100%;
  display: flex;
  height: 340px;
  overflow: hidden;
  background: var(--efu-card-bg);
  border: var(--style-border-always);
  border-radius: 12px;
  box-shadow: var(--efu-shadow-border);
  animation: slide-in 0.6s 0.1s backwards;
}
.home-center-left {
  flex: 1;
  position: relative;
  height: 100%;
  min-width: 0;
  overflow: hidden;
}
.home-center-banner {
  position: relative;
  width: 100%;
  height: 100%;
  overflow: hidden;
}
.home-center-banner-item {
  position: absolute;
  inset: 0;
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  width: 100%;
  height: 100%;
  padding: 2rem;
  opacity: 0;
  visibility: hidden;
  cursor: pointer;
  background-color: var(--efu-card-bg);
  transition: none;
}
.home-center-banner-item.active {
  opacity: 1;
  visibility: visible;
  z-index: 1;
}
.home-center-banner-item.has-banner-cover {
  padding: 0;
}
.home-center-banner-item.has-banner-cover .home-center-cover {
  width: 100%;
  max-width: 100%;
  height: 100%;
}
.home-center-banner-item.has-banner-cover .home-center-cover-img {
  width: 100%;
  height: 100%;
  max-width: 100%;
  max-height: 100%;
  object-fit: cover;
  mask-image: none;
}
.home-center-banner-item:focus-visible {
  outline: 2px solid var(--efu-white);
  outline-offset: -3px;
}
.home-center-cover {
  width: 80%;
  max-width: 80%;
  flex-shrink: 0;
  overflow: visible;
  display: flex;
  align-items: center;
  justify-content: center;
}
.home-center-cover-img {
  max-width: 100%;
  width: auto;
  height: auto;
  max-height: 100%;
  object-fit: contain;
  border-radius: 0;
  filter: blur(0);
  mask-image: radial-gradient(ellipse 60% 60% at center, #000 0, rgba(0,0,0,0.8) 30%, rgba(0,0,0,0.4) 50%, transparent 80%);
  mask-size: 100% 100%;
  mask-repeat: no-repeat;
  mask-position: center;
  transition: filter 0.5s ease;
}
.home-center-mask {
  position: absolute;
  left: 0;
  bottom: 0;
  z-index: 2;
  width: 100%;
  height: 120px;
  background: linear-gradient(to top, var(--home-center-theme, var(--efu-theme)) 0, transparent 100%);
  backdrop-filter: blur(16px) saturate(1.2);
  mask-image: linear-gradient(to top, #000 0, transparent 100%);
  pointer-events: none;
}
.home-center-title {
  position: absolute;
  left: 32px;
  bottom: 32px;
  z-index: 10;
  width: 80%;
  max-width: 80%;
  text-align: left;
  pointer-events: none;
}
.home-center-title a {
  display: -webkit-box;
  overflow: hidden;
  color: var(--efu-white);
  font-size: 28px;
  font-weight: 700;
  line-height: 1.4;
  -webkit-line-clamp: 2;
  -webkit-box-orient: vertical;
  pointer-events: auto;
  transition: color 0.3s;
}
.home-center-title a:hover {
  color: var(--efu-white);
}
.home-center-title-tag {
  display: flex;
  align-items: center;
  gap: 4px;
  margin-top: 2px;
  color: var(--efu-white);
  font-size: 12px;
  line-height: 24px;
  opacity: 0.8;
  text-shadow: 0 2px 20px rgba(0,0,0,0.15);
}
.home-center-title-tag i {
  font-size: 12px;
}
.home-center-indicators {
  display: none;
}
.home-center-indicator {
  display: block;
  width: 8px;
  height: 8px;
  padding: 0;
  border: 0;
  border-radius: 50%;
  background: rgba(255,255,255,0.4);
  cursor: pointer;
  transition: 0.3s;
}
.home-center-indicator.active {
  width: 24px;
  border-radius: 4px;
  background: rgba(255,255,255,0.9);
}
.home-center-right {
  display: flex;
  flex-shrink: 0;
  flex-direction: column;
  width: 30%;
  height: 100%;
  background: var(--current-theme, var(--efu-theme));
  transition: background-color 0.2s;
}
.home-center-list {
  display: flex;
  flex: 1;
  flex-direction: column;
}
.home-center-item {
  display: flex;
  align-items: center;
  gap: 15px;
  max-height: 20%;
  padding: 16px;
  cursor: pointer;
  background: rgba(0,0,0,0.12);
  transition: 0.2s;
}
.home-center-item:hover {
  background: rgba(0,0,0,0.06);
}
.home-center-item.active {
  background: rgba(255,255,255,0.14);
}
.home-center-item-icon {
  position: relative;
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
  width: 36px;
  min-width: 36px;
  height: 36px;
  overflow: hidden;
  border-radius: 8px;
  background: var(--efu-card-bg);
}
.home-center-item-icon::before {
  content: '';
  position: absolute;
  inset: 0;
  z-index: 1;
  border: var(--style-border-always);
  border-width: 2px;
  border-radius: 8px;
  box-shadow: var(--efu-shadow-white);
  opacity: 0.2;
  pointer-events: none;
}
.home-center-item-icon img {
  width: 100%;
  height: 100%;
  object-fit: cover;
}
.home-center-item-title {
  flex: 1;
  min-width: 0;
  overflow: hidden;
}
.home-center-item-title a {
  display: -webkit-box;
  overflow: hidden;
  color: var(--efu-white);
  font-size: 16px;
  line-height: 1.5;
  opacity: 0.85;
  text-overflow: ellipsis;
  white-space: nowrap;
  -webkit-line-clamp: 1;
  -webkit-box-orient: vertical;
  transition: color 0.2s;
}
.home-center-item-title a:hover,
.home-center-item-title a:focus-visible {
  color: var(--efu-white);
}
@media (max-width: 768px) {
  #home_center {
    margin-top: 0;
    padding: 0 16px;
  }
  .home-center-content {
    flex-direction: column;
    height: auto;
    border-radius: 12px;
  }
  .home-center-left {
    width: 100%;
  }
  .home-center-banner {
    display: flex;
    height: 200px;
    overflow-x: auto;
    overflow-y: hidden;
    scroll-snap-type: x mandatory;
    scrollbar-width: none;
    -webkit-overflow-scrolling: touch;
  }
  .home-center-banner::-webkit-scrollbar {
    display: none;
  }
  .home-center-banner-item {
    position: relative;
    min-width: 100%;
    width: 100%;
    flex-shrink: 0;
    padding: 16px;
    opacity: 1;
    visibility: visible;
    scroll-snap-align: start;
  }
  .home-center-banner-item.has-banner-cover .home-center-cover-img {
    object-position: 70% center;
  }
  .home-center-title {
    left: 16px;
    bottom: 16px;
    width: calc(100% - 32px);
    max-width: calc(100% - 32px);
  }
  .home-center-title a {
    font-size: 18px;
    pointer-events: none;
  }
  .home-center-title-tag {
    display: none;
  }
  .home-center-indicators {
    display: flex;
    align-items: center;
    justify-content: flex-start;
    gap: 6px;
    margin-top: 8px;
    pointer-events: none;
  }
  .home-center-indicator {
    width: 6px;
    height: 6px;
    pointer-events: auto;
  }
  .home-center-indicator.active {
    width: 20px;
  }
  .home-center-right {
    display: none;
  }
}
@media (prefers-reduced-motion: reduce) {
  .home-center-content,
  .home-center-cover-img,
  .home-center-indicator,
  .home-center-item {
    animation: none;
    transition: none;
  }
}
#category-bar {
  position: relative;
  display: flex;
  align-items: center;
  justify-content: space-between;
  width: 100%;
  min-height: 0;
  margin: 0;
  padding: 0;
  overflow: hidden;
  white-space: nowrap;
  background: transparent;
  border: 0;
  border-radius: 0;
  user-select: none;
  transition: 0.3s;
}
.category-bar-items {
  position: relative;
  display: flex;
  align-items: center;
  gap: 10px;
  height: auto;
  overflow-x: auto;
  overflow-y: hidden;
  white-space: nowrap;
  scrollbar-width: none;
}
.category-bar-items::-webkit-scrollbar {
  display: none;
}
.category-bar-item a {
  position: relative;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 4px;
  min-height: 38px;
  padding: 8px 18px;
  overflow: hidden;
  color: var(--efu-fontcolor);
  font-size: 14px;
  font-weight: 700;
  line-height: 1;
  background: var(--efu-card-bg);
  border: var(--style-border-always);
  border-radius: 999px;
  transition: 0.3s;
}
.category-bar-item a:hover {
  color: var(--efu-white);
  background: var(--efu-main);
}
.category-bar-item.select a {
  color: var(--efu-card-bg);
  background: var(--efu-main);
  border-color: var(--efu-main);
  box-shadow: var(--efu-shadow-main);
}
.category-bar-link-icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 14px;
  height: 14px;
}
.category-bar-link-icon i {
  font-size: 13px;
}
.category-bar-more-group {
  position: relative;
  z-index: 2;
  display: flex;
  align-items: center;
  flex-shrink: 0;
  gap: 6px;
}
.category-bar-more {
  position: relative;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  min-height: 38px;
  padding: 8px 18px;
  overflow: hidden;
  color: var(--efu-fontcolor);
  font-size: 14px;
  font-weight: 700;
  line-height: 1;
  background: var(--efu-card-bg);
  border: var(--style-border-always);
  border-radius: 999px;
  transition: 0.3s;
}
.category-bar-more:hover {
  color: var(--efu-white);
  background: var(--efu-main);
}
[data-theme='dark'] .home-category-bar .category-bar-item:not(.select) a::after,
[data-theme='dark'] .home-category-bar .category-bar-more::after {
  content: '';
  position: absolute;
  top: 0;
  left: 0;
  right: 0;
  height: 50%;
  border-radius: inherit;
  background: linear-gradient(to bottom, var(--current-banner-theme, var(--efu-theme)) 0, transparent 100%);
  opacity: 0.3;
  pointer-events: none;
}
@media (max-width: 768px) {
  .home-category-bar {
    position: static;
    width: 100%;
    margin: 0 !important;
    padding: 0;
    background: var(--efu-background);
  }
  #category-bar {
    height: auto;
    margin: 0;
    padding: 0;
    background: transparent;
    border: 0;
  }
  .category-bar-items {
    width: 100%;
    gap: 6px;
    padding: 0 16px;
    flex-wrap: nowrap;
  }
  .category-bar-item a {
    flex-shrink: 0;
    min-height: 38px;
    padding: 8px 18px;
    color: var(--efu-fontcolor);
    font-size: 14px;
    background: var(--efu-card-bg);
    border-radius: 50px;
    box-shadow: none;
  }
  .category-bar-item.select a {
    color: var(--efu-white);
    background: var(--efu-main);
    border-color: var(--efu-main);
    box-shadow: none;
  }
  .category-bar-more {
    display: none;
  }
}
#home {
  order: 1;
}
#page {
  order: 1;
}
span.tagsPageCount {
  background: var(--efu-secondbg);
  padding: 4px 4px;
  border-radius: 8px;
  color: var(--efu-secondtext);
  line-height: 1;
  text-align: center;
  min-width: 35px;
  display: inline-block;
  font-size: 1rem;
  margin-left: 4px;
}
.layout.layout--archive {
  flex-direction: column;
  align-items: stretch;
  gap: 12px;
}
.layout.layout--archive > .home-category-bar {
  width: 100%;
  max-width: 100%;
  flex-shrink: 0;
}
.archive-layout-row {
  display: flex;
  align-items: flex-start;
  gap: 8px;
  width: 100%;
}
.archive-layout-row > #page {
  flex: 1;
  min-width: 0;
  width: auto;
  padding: 0;
}
.archive-page-shell {
  overflow: hidden;
  margin-top: 0;
  background: var(--efu-card-bg);
  border: var(--style-border);
  border-radius: 20px;
  box-shadow: var(--efu-shadow-border);
}
.archive-page-section {
  padding: 18px 24px;
}
.archive-page-section + .archive-page-section {
  border-top: var(--style-border);
}
.archive-page-section-toolbar {
  padding-top: 14px;
  padding-bottom: 14px;
}
.archive-page-section-list {
  padding: 0;
}
.archive-page-toolbar,
.archive-page-years {
  display: flex;
  align-items: center;
  flex-wrap: nowrap;
  overflow-x: auto;
  -webkit-overflow-scrolling: touch;
  scrollbar-width: none;
}
.archive-page-toolbar::-webkit-scrollbar,
.archive-page-years::-webkit-scrollbar {
  display: none;
}
.archive-page-toolbar {
  justify-content: space-between;
  gap: 16px;
}
.archive-page-years {
  gap: 10px;
}
#archives-year-filter-list {
  display: contents;
}
.archive-year-button {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
  min-height: 32px;
  padding: 6px 16px;
  color: var(--efu-fontcolor);
  font-size: 14px;
  font-weight: 700;
  line-height: 1;
  white-space: nowrap;
  background: var(--efu-secondbg);
  border: 0;
  border-radius: 999px;
  cursor: pointer;
  transition: 0.3s;
}
.archive-year-button:hover {
  color: var(--efu-main);
}
.archive-year-button.is-active {
  color: var(--efu-card-bg);
  background: var(--efu-main);
  box-shadow: var(--efu-shadow-main);
}
.archive-page-list {
  display: grid;
  gap: 0;
}
.archive-page-state {
  padding: 32px 20px;
  color: var(--efu-secondtext);
  font-weight: 600;
  text-align: center;
}
.archive-page-section-pagination {
  padding-top: 14px;
}
.archive-page-section-pagination:empty {
  display: none;
}
.archive-page-section-pagination nav#pagination {
  width: 100%;
  margin: 0;
}
.archive-page-section-pagination .pagination {
  position: relative;
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 8px;
}
)css"
R"css(.archive-page-section-pagination button:focus-visible {
  outline: 2px solid var(--efu-theme);
  outline-offset: 2px;
}
@media (max-width: 1200px) {
  .archive-layout-row {
    flex-direction: column;
  }
  .archive-layout-row > #page,
  .archive-layout-row > #aside-content {
    width: 100%;
  }
}
@media (max-width: 768px) {
  .layout.layout--archive {
    gap: 8px;
    padding: 0;
  }
  .archive-layout-row {
    width: 100%;
  }
  .archive-layout-row > #page {
    width: 100%;
    padding: 0;
  }
  .archive-page-shell {
    margin: 0 16px;
    border-radius: 12px;
  }
  .archive-page-section-toolbar,
  .archive-page-section-pagination {
    padding-left: 12px;
    padding-right: 12px;
  }
  .archive-page-toolbar {
    gap: 0;
  }
  .archive-page-years {
    width: 100%;
    gap: 6px;
  }
  .archive-year-button {
    background: transparent;
  }
  .archive-year-button.is-active {
    color: var(--efu-white);
    background: var(--efu-main);
    box-shadow: none;
  }
  .archive-page-section-pagination .pagination {
    gap: 10px;
  }
}
body[data-type=music] #page-header #nav a {
  color: var(--efu-white);
}
body[data-type=music] #page-header.not-top-img #nav .back-home-button {
  color: var(--efu-white);
}
body[data-type=music] #page-header #nav #nav-right .nav-button a.console_switchbutton label i {
  background: var(--efu-white);
}
body[data-type=music] #page-header #nav #nav-right .nav-button a.console_switchbutton:hover label i {
  background: var(--efu-card-bg);
}
body[data-type=music] .page .layout#content-inner {
  background: none;
}
body[data-type=music] #page {
  padding: 0;
  background: transparent;
  overflow: hidden;
}
body[data-type=music] #footer {
  display: none;
}
body[data-type=links] {
  overflow-x: clip;
}
#page {
  background: 0 0;
  border: none;
  padding: 0;
  box-shadow: none;
  min-height: calc(100vh - 464px);
}
@media screen and (max-width: 768px) {
  #page {
    padding: 0 1rem;
  }
}
@media screen and (min-width: 768px) {
  > div:nth-child(1) > a::before {
    height: 24px;
    width: 44px;
    content: "";
    background-size: 38px 24px;
    position: absolute;
    top: 0;
    left: 0;
  }
  > a:nth-child(0) > i {
    padding-right: 8px;
  }
}
@media screen and (min-width: 768px) {
  .needEndHide.hide {
    bottom: -200px !important;
    opacity: 0;
  }
}
@media screen and (max-width: 768px) {
  .needEndHide {
    display: none !important;
  }
}
#post .post-copyright {
  background: var(--efu-secondbg);
  border-width: 1px;
  transition: 0.3s;
  position: relative;
  margin: 1rem 2rem 0.5rem;
  border-radius: 12px;
  padding: 34px 0 20px 0;
  border: var(--style-border-always);
}
@media screen and (max-width: 768px) {
  #post .post-copyright {
    box-shadow: var(--efu-shadow-border);
    padding: 1rem 1.3rem;
    margin: 0.5rem;
  }
}
#post .post-copyright .post-copyright__author_group .post-copyright__author_img {
  width: 64px;
  height: 64px;
  margin: auto;
  border-radius: 64px;
  overflow: hidden;
  position: absolute;
  left: calc(50% - 33px);
  top: -33px;
  border: var(--style-border-always);
  box-shadow: var(--efu-shadow-main);
}
#post .post-copyright .post-copyright__author_group .post-copyright__author_img img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  object-position: center;
  position: absolute;
  bottom: 0;
  left: 0;
}
#post .post-copyright .post-copyright__author_group .post-copyright__author_name {
  text-align: center;
  font-size: 20px;
  font-weight: 700;
  margin-top: 16px;
  color: var(--efu-fontcolor);
  line-height: 1;
}
#post .post-copyright .post-copyright__author_group .post-copyright__author_desc {
  text-align: center;
  font-size: 14px;
  color: var(--efu-secondtext);
  margin: 4px 10px 0;
  line-height: 1.5;
}
.post #page-header.post-bg {
  height: 24rem;
  background-color: var(--efu-background);
  transition: 0.6s;
  overflow: hidden;
}
.post #page-header.post-bg::before {
  position: absolute;
  top: 0;
  left: 0;
  display: block;
  width: 100%;
  height: 100%;
  background-color: var(--efu-main);
  content: "";
  opacity: 1;
  transition: 0.3s;
}
@media screen and (max-width: 768px) {
  .post #page-header.post-bg {
    height: 30rem;
    margin-bottom: -12px;
    background-color: var(--efu-main) !important;
    transition: 0s;
  }
  .post #page-header.post-bg::before {
    height: 15rem;
  }
}
.post .post-cover-aside {
  --post-cover-glow-x: 50%;
  --post-cover-glow-y: 50%;
  --post-cover-glow-opacity: 0;
  --post-cover-img-x: 0px;
  --post-cover-img-y: 0px;
  --post-cover-rotate-x: 0deg;
  --post-cover-rotate-y: 0deg;
  --post-cover-scale: 1;
  position: absolute;
  top: 50%;
  right: calc((100vw - 1400px) / 2 + 30px);
  z-index: 11;
  display: block;
  width: 300px;
  aspect-ratio: 16/9;
  overflow: hidden;
  border-radius: 16px;
  box-shadow: var(--efu-shadow-border);
  transform: translate3d(0, -50%, 0) perspective(900px) rotateX(var(--post-cover-rotate-x)) rotateY(var(--post-cover-rotate-y)) scale3d(var(--post-cover-scale), var(--post-cover-scale), 1);
  transform-style: preserve-3d;
  transition: transform 0.18s ease-out, box-shadow 0.18s ease-out;
}
.post .post-cover-aside::before,
.post .post-cover-aside::after {
  position: absolute;
  inset: 0;
  border-radius: inherit;
  content: "";
  opacity: var(--post-cover-glow-opacity);
  pointer-events: none;
  transition: opacity 0.18s ease-out;
}
.post .post-cover-aside::before {
  padding: 2px;
  background: radial-gradient(circle at var(--post-cover-glow-x) var(--post-cover-glow-y), #fff, rgba(255,255,255,0.7) 20%, rgba(255,255,255,0.1) 46%, rgba(255,255,255,0) 62%);
  transform: translateZ(26px);
  -webkit-mask: linear-gradient(#fff 0 0) content-box, linear-gradient(#fff 0 0);
  -webkit-mask-composite: xor;
  mask: linear-gradient(#fff 0 0) content-box, linear-gradient(#fff 0 0);
  mask-composite: exclude;
}
.post .post-cover-aside::after {
  background: radial-gradient(circle at var(--post-cover-glow-x) var(--post-cover-glow-y), rgba(255,255,255,0.22), rgba(255,255,255,0.08) 22%, rgba(255,255,255,0) 55%);
  mix-blend-mode: screen;
  transform: translateZ(25px);
}
.post .post-cover-aside:hover {
  --post-cover-glow-opacity: 1;
  --post-cover-scale: 1.035;
  box-shadow: var(--efu-shadow-main);
}
@media screen and (max-width: 1200px) {
  .post .post-cover-aside {
    display: none;
  }
}
.post .post-cover-aside .post-cover-aside-link {
  display: block;
  width: 100%;
  height: 100%;
  line-height: 0;
}
.post .post-cover-aside .post-cover-aside-img {
  display: block;
  width: 100%;
  height: 100%;
  border-radius: inherit;
  object-fit: cover;
  transform: translate3d(var(--post-cover-img-x), var(--post-cover-img-y), 24px) scale(1.08);
  transition: transform 0.18s ease-out;
}
@media (prefers-reduced-motion: reduce) {
  .post .post-cover-aside {
    transition: none;
  }
  .post .post-cover-aside::before,
  .post .post-cover-aside::after,
  .post .post-cover-aside .post-cover-aside-img {
    transition: none;
  }
  .post .post-cover-aside:hover {
    --post-cover-scale: 1;
  }
}
.post #post-info {
  position: absolute;
  top: 14px;
  z-index: 10;
  display: flex;
  flex-direction: column;
  align-items: flex-start;
  justify-content: center;
  gap: 16px;
  width: 100%;
  max-width: 1400px;
  height: calc(100% - 30px);
  margin: 0 auto;
  padding: 0 30px;
  color: var(--efu-white);
  animation: slide-in 0.6s 0s backwards;
}
@media screen and (max-width: 768px) {
  .post #post-info {
    top: auto;
    right: 0;
    bottom: 0;
    left: 0;
    align-items: center;
    justify-content: normal;
    gap: 0;
    width: 100%;
    max-width: none;
    height: fit-content;
    margin: 0;
    padding: 7rem 1rem 60px;
    background-image: linear-gradient(to bottom, transparent, var(--efu-main));
    text-align: center;
  }
  .post #post-info::after {
    position: absolute;
    bottom: 0;
    left: 0;
    z-index: 0;
    width: 100%;
    height: 200%;
    box-shadow: 0 -214px 287px 45px var(--efu-main-op) inset;
    content: "";
  }
}
.post #post-info #post-firstinfo,
.post #post-info .post-title,
.post #post-info #post-meta {
  width: calc(100% - 300px - 80px);
  max-width: none;
  margin-left: 40px;
}
@media screen and (max-width: 1200px) {
  .post #post-info #post-firstinfo,
  .post #post-info .post-title,
  .post #post-info #post-meta {
    width: calc(100% - 80px);
  }
}
.post #post-info .post-title {
  display: -webkit-box;
  height: calc(2 * 1.38em);
  min-height: calc(2 * 1.38em);
  margin-top: 4px;
  margin-bottom: 8px;
  padding: 0;
  overflow: hidden;
  color: var(--efu-white);
  font-size: 42px;
  font-weight: 700;
  line-height: 1.38;
  text-align: left;
  -webkit-box-orient: vertical;
  -webkit-line-clamp: 2;
}
@media screen and (max-width: 768px) {
  .post #post-info .post-title {
    z-index: 1;
    width: 100%;
    height: auto;
    min-height: 0;
    margin: 0.2rem auto !important;
    font-size: 1.2rem;
    line-height: 1.2;
    text-align: center;
    -webkit-line-clamp: 3;
  }
}
.post #post-info #post-meta {
  display: flex;
  color: var(--efu-white);
  font-size: 95%;
  user-select: none;
  transition: 0.3s;
}
@media screen and (max-width: 768px) {
  .post #post-info #post-meta {
    z-index: 1;
    align-items: center;
    justify-content: center;
    width: 100%;
    margin-left: 0;
    font-size: 90%;
  }
}
.post #post-info #post-meta a {
  color: inherit;
  text-decoration: none;
  transition: 0.3s;
}
.post #post-info #post-meta i {
  margin-right: 4px;
  font-size: 16px;
  line-height: 1;
}
.post #post-info #post-meta .meta-secondline {
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
  align-items: center;
  justify-content: flex-start;
  gap: 8px;
}
@media screen and (max-width: 768px) {
  .post #post-info #post-meta .meta-secondline {
    justify-content: center;
    width: 100%;
    text-align: center;
  }
}
.post #post-info #post-meta .meta-secondline > a.post-meta-pv {
  display: inline-flex;
  align-items: center;
  box-sizing: border-box;
  height: 32px;
  margin: 0;
  padding: 0 0.5rem;
  border-radius: 99px;
  background: var(--efu-white-op);
  color: var(--efu-white);
  line-height: 1;
  opacity: 1;
  transition: background 0.3s ease-out, color 0.3s ease-out;
}
@media screen and (max-width: 768px) {
  .post #post-info #post-meta .meta-secondline > a.post-meta-pv {
    line-height: 1.5;
  }
}
.post #post-info #post-meta .meta-secondline > a.post-meta-pv:hover {
  background: var(--efu-white);
  color: var(--efu-main);
}
.post #post-info #post-meta .meta-secondline > a.post-meta-pv:hover a {
  color: inherit;
}
.post #post-info #post-meta .meta-secondline .word-count,
.post #post-info #post-meta .meta-secondline .leancloud-visitors-count {
  font-weight: 800;
}
.post #post-info #post-firstinfo {
  display: flex;
  color: var(--efu-white);
  text-align: left;
  white-space: nowrap;
  user-select: none;
}
@media screen and (max-width: 768px) {
  .post #post-info #post-firstinfo {
    z-index: 1;
    align-items: center;
    justify-content: center;
    width: 100%;
    margin: 0 auto;
    text-align: center;
    white-space: normal;
  }
}
.post #post-info #post-firstinfo .meta-firstline {
  display: flex;
  align-items: center;
  height: 32px;
}
@media screen and (max-width: 768px) {
  .post #post-info #post-firstinfo .meta-firstline {
    flex-wrap: wrap;
    justify-content: center;
    width: fit-content;
    max-width: 100%;
    height: auto;
    margin: 0 auto 0.4rem;
  }
}
.post #post-info #post-firstinfo .meta-firstline .post-meta-original,
.post #post-info #post-firstinfo .meta-firstline span.post-meta-categories {
  height: 32px;
  border-radius: 99px;
  background: var(--efu-white-op);
  line-height: 32px;
  transition: 0.3s;
}
.post #post-info #post-firstinfo .meta-firstline .post-meta-original {
  display: flex;
  width: auto;
  margin: 0;
  padding: 0 0.5rem;
  color: var(--efu-white);
  font-size: 0.7rem;
  font-weight: 700;
}
.post #post-info #post-firstinfo .meta-firstline .post-meta-original:hover {
  background: var(--efu-white);
  color: var(--efu-main);
}
.post #post-info #post-firstinfo .meta-firstline span.post-meta-categories {
  margin-left: 8px;
}
.post #post-info #post-firstinfo .meta-firstline span.post-meta-categories:hover {
  background: var(--efu-white);
}
.post #post-info #post-firstinfo .meta-firstline span.post-meta-categories:hover a.post-meta-categories {
  color: var(--efu-main);
}
.post #post-info #post-firstinfo .meta-firstline span.post-meta-categories a.post-meta-categories {
  display: flex;
  width: 100%;
  height: 100%;
  padding: 0 0.5rem;
  color: var(--efu-white);
  font-size: 0.7rem;
}
.post #post-info #post-firstinfo .meta-firstline .tag_share {
  margin-left: 1rem;
}
@media screen and (max-width: 768px) {
  .post #post-info #post-firstinfo .meta-firstline .tag_share {
    display: none;
  }
}
.post #post-info #post-firstinfo .meta-firstline .tag_share .post-meta__tag-list {
  display: flex;
  flex-direction: row;
  align-items: center;
}
.post #post-info #post-firstinfo .meta-firstline .tag_share .post-meta__tag-list::-webkit-scrollbar {
  display: none;
}
.post #post-info #post-firstinfo .meta-firstline .tag_share .post-meta__tag-list .post-meta__tags {
  display: flex;
  flex-direction: row;
  align-items: center;
  margin-right: 8px;
  padding: 0 8px 0 4px;
  border-radius: 99px;
  color: var(--efu-white);
  opacity: 0.8;
}
.post #post-info #post-firstinfo .meta-firstline .tag_share .post-meta__tag-list .post-meta__tags:hover {
  background: var(--efu-white-op);
  color: var(--efu-white);
  opacity: 1;
}
#post #post-info {
  position: unset;
  height: auto;
  padding: 1rem 2rem;
  border-radius: 12px 12px 0 0;
  background: var(--efu-hovertext);
}
@media screen and (min-width: 768px) {
  #post #post-info {
    min-height: 250px;
  }
}
#post .post-tools {
  display: flex;
  width: 100%;
  justify-content: center;
  margin-top: 8px;
  flex-wrap: wrap;
  user-select: none;
}
)css"
R"css(#post .post-tools .post-tools-left {
  white-space: nowrap;
  display: flex;
  gap: 0.5rem;
  text-overflow: ellipsis;
  justify-content: center;
  flex-wrap: wrap;
}
#post .post-tools .post-tools-left #quit-box {
  position: fixed;
  width: 100vw;
  height: 100vh;
  background: rgba(0,0,0,0.2);
  top: 0;
  left: 0;
  opacity: 0.01;
  display: none;
  z-index: 101;
  margin: 0;
}
@media screen and (max-width: 768px) {
  #post .post-tools .post-tools-left #quit-box {
    height: calc(100vh - 380px);
  }
}
#post .post-tools-right {
  display: flex;
  align-items: center;
  flex-direction: row;
  justify-content: space-between;
  flex-wrap: wrap;
  padding: 0 2rem;
}
@media screen and (max-width: 768px) {
  #post .post-tools-right {
    padding: 0 0.5rem;
  }
}
#post .post-tools-right .tag_share .post-meta__tag-list {
  display: flex;
  padding: 0;
  width: 100%;
  flex-wrap: wrap;
  flex-direction: row;
}
#post .post-tools-right .tag_share .post-meta__tag-list a {
  margin-bottom: 8px;
  margin-right: 8px;
}
#post .post-tools-right .tag_share .post-meta__tag-list .post-meta__tags {
  background: var(--efu-card-bg);
  border: var(--style-border-always);
  color: var(--efu-fontcolor);
  border-radius: 8px;
  display: flex;
  align-items: center;
  white-space: nowrap;
  height: 40px;
  padding: 0 0.6rem;
  width: fit-content;
  font-size: 0.85em;
  transition: all 0.2s ease-in-out 0s;
}
#post .post-tools-right .tag_share .post-meta__tag-list .post-meta__tags:hover {
  background: var(--efu-lighttext);
  box-shadow: var(--efu-shadow-main);
  color: var(--efu-white);
}
#post .post-tools-right .tag_share .post-meta__tag-list .post-meta__tags:hover span.tagsPageCount {
  color: var(--efu-lighttext);
  background: var(--efu-maskbgdeep);
  transition: all 0.2s ease-in-out 0s;
}
#post .post-tools-right .tag_share .post-meta__tag-list .post-meta__tags span.tags-punctuation {
  font-size: 12px;
  margin-right: 1px;
  display: flex;
  align-items: center;
}
#post .post-tools-right .tag_share .post-meta__tag-list .post-meta__tags .tagsPageCount {
  padding: 2px;
  background: var(--efu-fontcolor);
  border: var(--style-border-always);
  min-width: 22.5px;
  display: inline-block;
  border-radius: 4px;
  text-align: center;
  font-size: 0.6rem;
  color: var(--efu-card-bg);
  margin-left: 4px;
}
#post #pagination {
  width: auto;
  overflow: hidden;
  position: inherit;
  border: var(--style-border-always);
}
#post #pagination div:only-child.next-post {
  width: 100%;
}
#post #pagination div:only-child.next-post a {
  border-left: 0;
}
@media screen and (min-width: 1300px) {
  #post #pagination {
    position: fixed;
    width: 300px;
    bottom: -100px;
    right: 20px;
    z-index: 12;
    height: fit-content;
    transition: cubic-bezier(0.42, 0, 0.3, 1.11) 0.3s;
    border: var(--style-border);
    border-radius: 12px;
    overflow: hidden;
    cursor: pointer;
    opacity: 0;
  }
}
@media screen and (max-width: 768px) {
  #post #pagination {
    border-radius: 12px;
    border: var(--style-border-always);
    box-shadow: var(--efu-shadow-border);
  }
}
#post #pagination.pagination-post {
  margin: 0 2rem 1rem;
  background: var(--efu-card-bg);
}
@media screen and (min-width: 768px) {
  #post #pagination.pagination-post {
    border-radius: 12px;
  }
}
#post #pagination .next-post {
  background: var(--efu-secondbg);
}
@media screen and (min-width: 1300px) {
  #post #pagination .next-post {
    background: var(--efu-maskbgdeep);
    backdrop-filter: blur(5px);
    transform: translateZ(0);
  }
}
@media screen and (max-width: 768px) {
  #post #pagination .next-post {
    background: var(--efu-card-bg);
  }
}
@media screen and (min-width: 1300px) {
  #post #pagination .next-post.pull-full {
    width: 100%;
  }
}
#post #pagination .next-post {
  width: 50%;
}
@media screen and (min-width: 1300px) {
  #post #pagination .next-post {
    text-align: left;
    position: relative;
  }
}
@media screen and (max-width: 768px) {
  #post #pagination .next-post {
    width: 100%;
  }
}
#post #pagination .next-post .label {
  color: var(--efu-fontcolor);
  text-transform: uppercase;
  font-size: 90%;
}
@media screen and (min-width: 1300px) {
  #post #pagination .next-post .label {
    color: var(--efu-fontcolor);
    font-weight: 700;
    font-size: 12px;
    margin-bottom: 0.5rem;
    border-bottom: var(--style-border);
    line-height: 1;
    padding-bottom: 0.5rem;
  }
}
@media screen and (max-width: 768px) {
  #post #pagination .next-post .label {
    text-align: left;
  }
}
#post #pagination .next-post a {
  position: relative;
  display: block;
  overflow: hidden;
  height: 150px;
}
@media screen and (min-width: 768px) {
  #post #pagination .next-post a:hover {
    background: var(--efu-main);
  }
  #post #pagination .next-post a:hover div {
    color: var(--efu-white);
  }
}
@media screen and (max-width: 768px) {
  #post #pagination .next-post a:hover {
    background: var(--efu-none);
  }
}
#post #pagination .next-post .pagination-info {
  text-align: right;
}
@media screen and (min-width: 1300px) {
  #post #pagination .next-post .pagination-info {
    text-align: left;
  }
}
@media screen and (min-width: 768px) {
  #post #pagination .next-post a {
    border-left: var(--efu-main-op);
    border-left-width: 0.5px;
    border-left-style: solid;
    display: flex;
    align-items: flex-start;
    height: 150px;
  }
}
@media screen and (min-width: 1300px) {
  #post #pagination .next-post a {
    border: none;
    height: fit-content;
    padding: 0.5rem 0;
  }
}
#post #pagination .pagination-info {
  position: absolute;
  top: 50%;
  padding: 1rem 2rem;
  width: 100%;
  transform: translate(0, -50%);
}
@media screen and (min-width: 768px) {
  #post #pagination .pagination-info {
    padding: 1rem 1.5rem 1rem 1.5rem;
    position: relative;
    display: flex;
    top: 0;
    transform: none;
    flex-direction: column;
    justify-content: center;
    margin: auto;
    height: 100%;
  }
}
@media screen and (min-width: 1300px) {
  #post #pagination .pagination-info {
    padding: 0.5rem 1rem;
    transform: none;
  }
}
#post #pagination .next_info {
  color: var(--efu-fontcolor);
  font-weight: 700;
  -webkit-line-clamp: 2;
  white-space: normal;
  line-height: 1.3;
  font-size: 0.9rem;
  display: -webkit-box;
  -webkit-box-orient: vertical;
  overflow: hidden;
  margin-bottom: 10px;
}
@media screen and (min-width: 1300px) {
  #post #pagination .next_info {
    font-size: 14px;
    font-weight: 400;
    margin-bottom: 0;
  }
}
@media screen and (max-width: 768px) {
  #post #pagination .next_info {
    text-align: left;
  }
}
.post-ai {
  background: var(--efu-secondbg);
  border-radius: 12px;
  padding: 12px;
  line-height: 1.3;
  border: var(--style-border-always);
  margin-top: 16px;
  min-height: 101.22px;
  box-shadow: var(--efu-shadow-border);
}
@media screen and (max-width: 768px) {
  .post-ai {
    margin-top: 0;
  }
}
#post {
  border: var(--style-border);
  border-radius: var(--radius);
  box-shadow: var(--efu-shadow-border);
  background: var(--efu-card-bg);
}
.post-radius-bottom {
  border-radius: var(--radius) var(--radius) 0 0;
  position: absolute;
  bottom: 0;
  left: 0;
  right: 0;
  height: 10px;
  background: var(--efu-background);
  z-index: 2;
  pointer-events: none;
}
[data-theme=dark] {
  --efu-theme: #3498db;
  --efu-theme-op: rgba(52,152,219,0.137);
  --efu-theme-op-deep: rgba(52,152,219,0.867);
  --efu-theme-none: rgba(52,152,219,0);
  --efu-nav-hover-text: #1b1c20;
  --efu-blue: #0084ff;
  --efu-red: #ff3842;
  --efu-pink: #d44040;
  --efu-green: #3e9f50;
  --efu-purple: #7a60d2;
  --efu-yellow: #ffc93e;
  --efu-yellow-op: rgba(255,201,62,0.188);
  --efu-orange: #ff953e;
  --efu-fontcolor: #f7f7fa;
  --efu-reverse: #fff;
  --efu-maskbg: rgba(0,0,0,0.6);
  --efu-maskbgdeep: rgba(0,0,0,0.85);
  --efu-hovertext: #0a84ff;
  --efu-ahoverbg: #fff;
  --efu-lighttext: var(--efu-theme);
  --efu-secondtext: #a1a2b8;
  --efu-scrollbar: rgba(200,200,223,0.4);
  --efu-card-btn-bg: #30343f;
  --efu-post-blockquote-bg: #000;
  --efu-post-tabs-bg: #121212;
  --efu-secondbg: #30343f;
  --efu-secondbg-bg: #21232a;
  --efu-shadow-nav: 0 5px 20px 0px rgba(28,28,28,0.4);
  --efu-card-bg: #1b1c20;
  --efu-card-bg-op: var(--efu-white-op);
  --efu-card-bg-none: rgba(29,27,38,0);
  --efu-shadow-lightblack: 0 5px 12px -5px rgba(102,68,68,0);
  --efu-shadow-light2black: 0 5px 12px -5px rgba(102,68,68,0);
  --efu-card-border: #3d3d3f;
  --efu-shadow-border: 0 8px 16px -4px rgba(0,0,0,0.314);
  --efu-shadow-glass: 0 5px 100px -5px rgba(0,0,0,0.55);
  --efu-shadow-glass-inset: rgba(255,255,255,0.9) 1.1px 2.2px 0.5px -1.8px inset, rgba(255,255,255,0.9) -1px -2.2px 0.5px -1.8px inset, rgba(0,0,0,0.1) 2px 3px 2px 0 inset;
  --style-border: 1px solid var(--efu-card-border);
  --style-border-always: 1px solid var(--efu-card-border);
  --style-border-hover: 1px solid var(--efu-theme);
  --style-border-hover-always: 1px solid var(--efu-theme);
  --style-border-dashed: 1px dashed var(--efu-theme-op);
  --style-border-forever: 2px solid var(--efu-lighttext);
  --efu-hl-bg: #1c1e1e;
  --efu-hltools-bg: #454a50;
  --efu-background: #18171d;
}
[data-theme=light], [data-theme=auto] {
  --efu-theme: #f1c40f;
  --efu-theme-op: rgba(241,196,15,0.137);
  --efu-theme-op-deep: rgba(241,196,15,0.867);
  --efu-theme-op-light: rgba(66,89,239,0.051);
  --efu-theme-none: rgba(241,196,15,0);
  --efu-nav-hover-text: #363636;
  --efu-blue: #425aef;
  --efu-red: #f04a63;
  --efu-pink: #ff7c7c;
  --efu-green: #57bd6a;
  --efu-yellow: #c28b00;
  --efu-yellow-op: rgba(217,156,0,0.102);
  --efu-orange: #e38100;
  --efu-purple: #7a60d2;
  --efu-fontcolor: #363636;
  --efu-reverse: #000;
  --efu-maskbg: rgba(255,255,255,0.6);
  --efu-maskbgdeep: rgba(255,255,255,0.85);
  --efu-hovertext: var(--efu-main);
  --efu-ahoverbg: #f7f7fa;
  --efu-lighttext: var(--efu-main);
  --efu-secondtext: rgba(60,60,67,0.8);
  --efu-scrollbar: rgba(60,60,67,0.4);
  --efu-card-btn-bg: #edf0f7;
  --efu-post-blockquote-bg: #fafcff;
  --efu-post-tabs-bg: #f2f5f8;
  --efu-secondbg: #f7f7f9;
  --efu-secondbg-bg: var(--efu-secondbg);
  --efu-shadow-nav: 0 5px 12px -5px rgba(102,68,68,0.05);
  --efu-card-bg: #fff;
  --efu-card-bg-op: var(--efu-black-op);
  --efu-card-bg-none: rgba(255,255,255,0);
  --efu-shadow-lightblack: 0 5px 12px -5px rgba(102,68,68,0);
  --efu-shadow-light2black: 0 5px 12px -5px rgba(102,68,68,0);
  --efu-card-border: #e3e8f7;
  --efu-shadow-border: 0 8px 16px -4px rgba(44,45,48,0.047);
  --efu-shadow-glass: 0 5px 100px -5px rgba(140,140,140,0.55);
  --efu-shadow-glass-inset: 0 1px 2px rgba(255,255,255,0.7) inset;
  --style-border: 1px solid var(--efu-card-border);
  --style-border-always: 1px solid var(--efu-card-border);
  --style-border-hover: 1px solid var(--efu-main);
  --style-border-hover-always: 1px solid var(--efu-main);
  --style-border-dashed: 1px dashed var(--efu-theme-op);
  --style-border-forever: 2px solid var(--efu-main);
  --efu-navbg: var(--efu-theme-op);
  --efu-hl-bg: #fff;
  --efu-hltools-bg: #e7e7e7;
  --efu-background: #f7f9fe;
}
@media screen and (max-width: 768px) {
  :root {
    --style-border: 0px solid var(--efu-none);
    --style-border-hover: 0px solid var(--efu-main);
  }
}
#rightside {
  position: fixed;
  right: -2.5rem;
  bottom: 20px;
  z-index: 1000;
  opacity: 0;
  transition: opacity 0.3s, transform 0.5s cubic-bezier(0.4, 0, 0.2, 1);
}
#rightside.needEndHide {
  display: block !important;
}
#rightside.hide.needEndHide {
  bottom: 0 !important;
  transform: none !important;
}
#rightside button {
  display: flex;
  align-items: center;
  justify-content: center;
  position: relative;
  flex: 0 0 40px;
  width: 40px;
  height: 40px;
  margin: 0;
  padding: 0;
  overflow: hidden;
  color: var(--efu-fontcolor);
  background: transparent;
  border: 0;
  border-radius: 20px;
  font-size: 16px;
  line-height: 1;
  text-align: center;
  cursor: pointer;
  transition: color 0.2s, background 0.2s, transform 0.2s, box-shadow 0.2s;
}
#rightside button:hover,
#rightside button:focus-visible {
  color: var(--efu-white);
  background: var(--efu-main);
  box-shadow: 0 4px 12px var(--efu-main-op);
}
#rightside button:active {
  transform: scale(0.88);
}
#rightside button:focus-visible {
  outline: 2px solid var(--efu-main);
  outline-offset: -2px;
}
#rightside button i,
#rightside button span {
  position: relative;
  z-index: 1;
  pointer-events: none;
}
#rightside button i {
  font-size: 16px;
  transition: transform 0.25s;
}
@media screen and (max-width: 768px) {
  #rightside {
    bottom: 15px;
  }
  #rightside button {
    flex-basis: 38px;
    width: 38px;
    height: 38px;
    border-radius: 19px;
    font-size: 14px;
  }
}.article-container{--st-space-1:4px;--st-space-2:8px;--st-space-3:12px;--st-space-4:16px;--st-space-5:24px;--st-radius-sm:8px;--st-radius-md:10px;--st-radius-lg:14px;--st-radius-pill:999px;--st-surface:var(--efu-card-bg,#fff);--st-surface-muted:var(--efu-secondbg,#f7f7f9);--st-text:var(--efu-fontcolor,#363636);--st-text-muted:var(--efu-secondtext,rgba(60,60,67,0.72));--st-accent:var(--efu-main,#425aef);--st-accent-soft:var(--efu-theme-op,rgba(66,90,239,0.12));--st-border:var(--efu-card-border,#e3e8f7);--st-shadow:var(--efu-shadow-border,0 8px 24px rgba(44,45,48,0.06));--st-shadow-hover:var(--efu-shadow-main,0 12px 28px rgba(66,90,239,0.16));--st-motion:180ms cubic-bezier(.2,.7,.2,1)}
@media(prefers-color-scheme:dark) {
[data-theme=auto] {
  --efu-theme: #3498db;
  --efu-theme-op: rgba(52,152,219,0.137);
  --efu-theme-op-deep: rgba(52,152,219,0.867);
  --efu-theme-none: rgba(52,152,219,0);
  --efu-nav-hover-text: #1b1c20;
  --efu-blue: #0084ff;
  --efu-red: #ff3842;
  --efu-pink: #d44040;
  --efu-green: #3e9f50;
  --efu-purple: #7a60d2;
  --efu-yellow: #ffc93e;
  --efu-yellow-op: rgba(255,201,62,0.188);
  --efu-orange: #ff953e;
  --efu-fontcolor: #f7f7fa;
  --efu-reverse: #fff;
  --efu-maskbg: rgba(0,0,0,0.6);
  --efu-maskbgdeep: rgba(0,0,0,0.85);
)css"
R"css(  --efu-hovertext: #0a84ff;
  --efu-ahoverbg: #fff;
  --efu-lighttext: var(--efu-theme);
  --efu-secondtext: #a1a2b8;
  --efu-scrollbar: rgba(200,200,223,0.4);
  --efu-card-btn-bg: #30343f;
  --efu-post-blockquote-bg: #000;
  --efu-post-tabs-bg: #121212;
  --efu-secondbg: #30343f;
  --efu-secondbg-bg: #21232a;
  --efu-shadow-nav: 0 5px 20px 0px rgba(28,28,28,0.4);
  --efu-card-bg: #1b1c20;
  --efu-card-bg-op: var(--efu-white-op);
  --efu-card-bg-none: rgba(29,27,38,0);
  --efu-shadow-lightblack: 0 5px 12px -5px rgba(102,68,68,0);
  --efu-shadow-light2black: 0 5px 12px -5px rgba(102,68,68,0);
  --efu-card-border: #3d3d3f;
  --efu-shadow-border: 0 8px 16px -4px rgba(0,0,0,0.314);
  --efu-shadow-glass: 0 5px 100px -5px rgba(0,0,0,0.55);
  --efu-shadow-glass-inset: rgba(255,255,255,0.9) 1.1px 2.2px 0.5px -1.8px inset, rgba(255,255,255,0.9) -1px -2.2px 0.5px -1.8px inset, rgba(0,0,0,0.1) 2px 3px 2px 0 inset;
  --style-border: 1px solid var(--efu-card-border);
  --style-border-always: 1px solid var(--efu-card-border);
  --style-border-hover: 1px solid var(--efu-theme);
  --style-border-hover-always: 1px solid var(--efu-theme);
  --style-border-dashed: 1px dashed var(--efu-theme-op);
  --style-border-forever: 2px solid var(--efu-lighttext);
  --efu-hl-bg: #1c1e1e;
  --efu-hltools-bg: #454a50;
  --efu-background: #18171d;
}
}
)css";
} // namespace kibo::web
