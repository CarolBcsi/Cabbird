// SPDX-License-Identifier: AGPL-3.0-only
#include "report.hpp"
#include "cabbird/sdk/version.h"

#include <windows.h>
#include <miniz.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <deque>
#include <fstream>
#include <stdexcept>

namespace feedback {
namespace {
using Json=nlohmann::json;
using View=std::string_view;
constexpr View builtin[]{
#include "builtin_ids.inc"
};

bool Plain(const fs::path& p,bool folder) {
    const auto flags=GetFileAttributesW(p.c_str());
    return flags!=INVALID_FILE_ATTRIBUTES && !(flags&FILE_ATTRIBUTE_REPARSE_POINT) &&
           bool(flags&FILE_ATTRIBUTE_DIRECTORY)==folder;
}

bool HasText(View s) noexcept { return s.find_first_not_of(" \t\n\r")!=s.npos; }
bool Clean(View s) noexcept {
    // The player's own description is public too. Block accidental secrets
    // and pasted system paths. Do not change the text after preview.
    for (const unsigned char c:s) if (c<32 || c==127 || c=='@') return false;
    for (auto prefix:{"ghp_","gho_","ghu_","ghs_","github_pat_","Bearer ","bearer ","access_token=",
                     "Authorization:","PRIVATE KEY",":\\",":/Users/","password=","Cookie:","<script"})
        if (s.find(prefix)!=s.npos) return false;
    return true;
}

View Field(const Json& value,const char* key) {
    auto it=value.find(key);
    if (it==value.end() || !it->is_string()) return {};
    return it->get_ref<const std::string&>();
}

View Pick(View value,std::initializer_list<View> labels,View other="-") {
    for (auto label:labels) if (value==label) return label;
    return other;
}

std::string Tail(const fs::path& file,std::size_t limit) {
    if (!Plain(file,false)) return {};
    std::ifstream in(file,std::ios::binary|std::ios::ate);
    if (!in || in.tellg()<=0) return {};
    const auto end=static_cast<std::uintmax_t>(in.tellg());
    auto count=static_cast<std::size_t>((std::min)(end,static_cast<std::uintmax_t>(limit)));
    in.seekg(-static_cast<std::streamoff>(count),std::ios::end);
    std::string raw(count,0);
    in.read(raw.data(),static_cast<std::streamsize>(count));
    raw.resize(static_cast<std::size_t>(in.gcount()));
    if (end>count) {
        const auto first=raw.find('\n');
        if (first==raw.npos) return {};
        raw.erase(0,first+1);
    }
    return raw;
}

void Lines(View text,const auto& parse) {
    while (!text.empty()) {
        const auto e=text.find('\n');
        if (e==text.npos) break; // may still be being written
        if (e && e<=16384) parse(text.substr(0,e));
        text.remove_prefix(e+1);
    }
}

std::string Metrics(View msg) {
    std::string out;
    for (View word:{"timeout","failed","denied","unavailable","rejected","cleanup","invalid",
                   "exception","not found","missing","disabled","cancelled","interrupted","unsupported"})
        if (msg.find(word)!=msg.npos) out+=" "+std::string(word);
    for (View key:{"code","status","error","result","elapsed_ms","wait_ms","duration_ms",
                  "attached","warp","renderer","failed","loaded","skipped","reclaimed"}) {
        const auto token=std::string(key)+"=";
        auto index=msg.find(token);
        if (index==msg.npos || (index && View(" \t,;[(").find(msg[index-1])==View::npos)) continue;
        const auto suffix=msg.substr(index+token.size());
        const auto value=suffix.substr(0,suffix.find_first_of(",; \t\r)]"));
        if (key=="renderer") {
            const auto renderer=Pick(value,{"warp","dx11","d3d11","hardware"},"");
            if (!renderer.empty()) out+=" renderer="+std::string(renderer);
        } else if (!value.empty() && value.size()<=5 && value.find_first_not_of("0123456789")==value.npos) {
            unsigned n{};
            if (std::from_chars(value.data(),value.data()+value.size(),n).ec==std::errc{} &&
                n<=65535 && ((key!="attached" && key!="warp") || n<=1))
                out+=" "+token+std::to_string(n);
        }
    }
    return out;
}

// Build lines exclusively from known names, categories and bounded counters.
// No raw message, identifier from a third-party plugin, account, command,
// thread/process/session number, timestamp, storage, settings or log path.
struct Timeline {
    std::deque<std::pair<std::string,unsigned>> events, important;
    void Append(std::string text,bool warning) {
        auto& group=warning?important:events;
        if (!group.empty() && group.back().first==text) { ++group.back().second; return; }
        group.emplace_back(std::move(text),1u);
        if (group.size()>(warning?48u:32u)) group.pop_front();
    }
    void Event(View line) {
        auto row=Json::parse(line,[](int depth,auto,const auto&){
            if (depth>8) throw std::invalid_argument("Nested log");
            return true;
        },false);
        if (!row.is_object()) return;
        const auto level=Pick(Field(row,"level"),{"trace","debug","info","warning","warn","error","critical","fatal"},"");
        if (level.empty()) return;
        const auto domain=Pick(Field(row,"thread_domain"),{"game","worker","render","lifecycle","platform"});
        const auto key=Field(row,"event_id");
        const auto event=key.starts_with("plugin.") ?
            "plugin."+std::string(Pick(key.substr(7),{"host","manager","fault","load","unload","cache.sweep"},"other")) :
            std::string(Pick(key,{"platform.game_tick_stall","platform.ui_stall",
                "platform.ui_fault","platform.start","platform.stop","runtime.start","runtime.stop"},"other"));
        const bool warning=level!="trace" && level!="debug" && level!="info";
        const auto id=Field(row,"plugin_id");
        auto it=std::find(std::begin(builtin),std::end(builtin),id);
        const auto module=it==std::end(builtin)?View("-"):*it;
        const auto extras=Metrics(Field(row,"message"));
        if (!warning && extras.empty() && event!="platform.game_tick_stall" && event!="platform.ui_stall") return;
        Append(std::string(level)+" "+std::string(domain)+" "+std::string(event)+" "+std::string(module)+extras,warning);
    }
    std::string Print() const {
        std::string result;
        const auto rows=[&](View label,const auto& group) {
            if (group.empty()) return;
            result+=label;
            for (const auto& [line,n]:group) {
                if (n>1) result+=std::to_string(n)+"x ";
                result+=line+"\n";
            }
        };
        rows("Warnings and errors\n",important);
        rows("Recent runtime events\n",events);
        return result;
    }
};

std::string Encode(View value) {
    std::string encoded;
    constexpr char hex[]="0123456789ABCDEF";
    for (const unsigned char c:value) {
        if ((c>='0'&&c<='9') || (c>='A'&&c<='Z') || (c>='a'&&c<='z') || c=='.' || c=='-' || c=='_')
            encoded+=static_cast<char>(c);
        else { encoded+='%'; encoded+=hex[c>>4]; encoded+=hex[c&15]; }
    }
    return encoded;
}
} // namespace

std::string ReadDiagnostics(const fs::path& state) {
    auto dir=state.lexically_normal();
    if (!dir.has_filename()) dir=dir.parent_path();
    const auto plugins=dir.parent_path(), base=plugins.parent_path(), home=base.parent_path();
    if (!dir.is_absolute() || dir.filename()!=L"carolbcsi.player-feedback" ||
        plugins.filename()!=L"plugins" || base.filename()!=L"state" || !Plain(home,true) ||
        !Plain(base,true) || !Plain(plugins,true)) return {};
    Timeline log;
    if (Plain(home/"logs",true)) {
        const auto raw=Tail(home/"logs"/"cabbird-runtime.jsonl",384u*1024);
        Lines(raw,[&](View line) { try { log.Event(line); } catch (...) {} });
    }
    const auto platform=Tail(home/"cabbird-platform.log",48u*1024);
    Lines(platform,[&](View line) {
        const auto status=Metrics(line);
        if (!status.empty()) log.Append("platform"+status,false);
    });
    return log.Print();
}

bool Valid(const Draft& d) noexcept {
    return HasText(d.title) && HasText(d.problem) && d.title.size()<=200 && d.problem.size()<=2048 &&
        d.steps.size()<=2048 && d.expected.size()<=2048 &&
        Clean(d.title) && Clean(d.problem) && Clean(d.steps) && Clean(d.expected);
}

Report Prepare(const Draft& d,const fs::path& state,const Headings& labels) {
    if (!Valid(d)) throw std::invalid_argument("Invalid draft");
    Report r;
    r.feature=d.feature;
    r.title=(d.feature?"[Feature] ":"[Bug] ")+d.title;
    if (!d.feature && d.attach) {
        r.diagnostics=ReadDiagnostics(state);
        r.noLog=r.diagnostics.empty();
    }
    // The issue and its readable preview share the exact same field values.
    // Only the Markdown layout and the diagnostic fold differ.
    const auto section=[&](const std::string& label,const char* fallback,const std::string& text) {
        if (!HasText(text)) return;
        const std::string heading=label.empty()?fallback:label;
        r.body+="### "+heading+"\n\n    "+text+"\n\n";
        r.display+=heading+"\n"+text+"\n\n";
    };
    section(labels.problem,d.feature?"Use case":"Observed behavior",d.problem);
    section(labels.steps,d.feature?"Proposed workflow":"Steps to reproduce",d.steps);
    section(labels.expected,d.feature?"Expected benefit":"Expected behavior",d.expected);
    const std::string version="Cabbird " CABBIRD_SDK_VERSION_STRING " / Windows x64\n";
    r.body+=version;
    r.display+=version;
    if (!r.diagnostics.empty()) r.display+="\n"+
        (labels.diagnostics.empty()?"Filtered diagnostics":labels.diagnostics)+"\n"+r.diagnostics;
    if (!r.diagnostics.empty()) r.body+="\n<details><summary>Filtered diagnostics</summary>\n\n```text\n"+
        r.diagnostics+"```\n</details>\n";
    return r;
}
std::string Report::Payload() const {
    return Json{{"title",title},{"body",body},{"labels",Json::array({feature?"enhancement":"bug"})}}.dump();
}
std::string Report::WebUrl() const {
    // Diagnostics and the description stay off URL history.
    return std::string(Issues)+"/new?template="+(feature?"feature_request.md":"bug_report.md")+"&title="+Encode(title);
}

fs::path SaveZip(const fs::path& state,const Report& report) {
    auto dir=state.lexically_normal();
    if (!dir.has_filename()) dir=dir.parent_path();
    if (!dir.is_absolute() || dir.filename()!=L"carolbcsi.player-feedback") return {};
    fs::create_directories(dir);
    if (!Plain(dir,true)) return {};
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_heap(&zip,0,0)) return {};
    struct End { mz_zip_archive& z; ~End(){mz_zip_writer_end(&z);} } end{zip};
    const auto md="# "+report.title+"\n\n"+report.body;
    if (!mz_zip_writer_add_mem(&zip,"issue.md",md.data(),md.size(),6u)) return {};
    if (!report.diagnostics.empty() && !mz_zip_writer_add_mem(&zip,"diagnostics.txt",report.diagnostics.data(),
            report.diagnostics.size(),6u)) return {};
    void* bytes{};
    std::size_t size{};
    if (!mz_zip_writer_finalize_heap_archive(&zip,&bytes,&size)) return {};
    struct Free { void* data; ~Free(){mz_free(data);} } freeData{bytes};
    auto path=dir/("feedback-"+std::to_string(GetTickCount64())+".zip");
    HANDLE file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file==INVALID_HANDLE_VALUE) return {};
    DWORD count{};
    const bool saved=WriteFile(file,bytes,static_cast<DWORD>(size),&count,nullptr) && count==size && FlushFileBuffers(file);
    CloseHandle(file);
    if (!saved) { DeleteFileW(path.c_str());return {}; }
    return path;
}
} // namespace feedback
