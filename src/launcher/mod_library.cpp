// SPDX-License-Identifier: AGPL-3.0-only
// Native port of the library and GameBanana catalog from crow48690's #344.
// The shared directory and [mod] setting are compatible with AzurModManager 0.1.3.
#include "cabbird/launcher/mod_library.hpp"
#include "cabbird/plugin_package.hpp"
#include "cabbird/reliable_storage.hpp"
#include "cabbird/safe_zip.hpp"

#include <shellapi.h>
#include <objbase.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cctype>
#include <set>
#include <span>
#include <string_view>

namespace cabbird::launcher::mods {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;

std::string Utf8(const fs::path& path) {
    const auto bytes = path.u8string();
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}
std::string Lower(std::string text) {
    for (char& ch : text) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return text;
}
std::string_view Trim(std::string_view value) {
    const auto from = value.find_first_not_of(" \t\r\n");
    if (from == value.npos) return {};
    return value.substr(from, value.find_last_not_of(" \t\r\n") - from + 1);
}
void CheckPath(const fs::path& path) {
    const auto attr = GetFileAttributesW(path.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || attr & FILE_ATTRIBUTE_REPARSE_POINT) throw Error::File;
}
void CheckParents(const fs::path& path) {
    if (!path.is_absolute() || path != path.lexically_normal()) throw Error::File;
    auto current = path.root_path();
    for (const auto& component : path.relative_path()) {
        current /= component;
        CheckPath(current);
    }
}
fs::path Repository(const fs::path& root, bool create) {
    CheckParents(root);
    auto path = root;
    for (const auto* part : {L"tools", L"AzurModManager", L"mods"}) {
        path /= part;
        if (create) fs::create_directory(path);
        if (fs::exists(path)) CheckPath(path);
    }
    return path;
}
bool SafeName(const fs::path& name) {
    return name.has_filename() && name == name.filename() &&
           ValidatePluginPackageRelativePath(Utf8(name)).Ok() &&
           !Lower(Utf8(name)).starts_with("disabled");
}

// Record the value's byte range so editing the switch preserves the user's
// line endings, BOM, comments and unrelated sections (including other enabled keys).
struct Metadata {
    std::string text, name, author, version;
    std::size_t at{std::string::npos}, length{}, section{std::string::npos}, bom{};
    bool enabled{true}, editable{true};

    std::vector<Controls> controls;

    // Only read INI data. Keep the author's actual binding expressions intact,
    // including no_modifiers, negative modifiers and multiple alternatives.
    void Parse(std::string_view ini, const fs::path& source, bool primary) {
        if (ini.find('\0') != ini.npos) throw Error::Unsupported;
        const auto offset=ini.starts_with("\xef\xbb\xbf") ? 3u : 0u;
        if (primary) bom=offset;
        const bool disabled=std::ranges::any_of(source, [](const auto& part) {
            return Lower(Utf8(part)).starts_with("disabled");
        });
        bool top=true, mod=false, active=false;
        Controls control;
        std::set<std::pair<bool, std::string>> bindings;
        const auto finish=[&] {
            if (!bindings.empty()) controls.push_back(std::move(control));
            control={};
            bindings.clear();
        };
        std::size_t line_number{};
        for (std::size_t start=offset; start<ini.size();) {
            ++line_number;
            const auto next=ini.find('\n',start);
            auto line=ini.substr(start,next-start);
            start=next==ini.npos ? ini.size() : next+1;
            line=Trim(line.substr(0,line.find_first_of(";#")));
            if (line.empty()) continue;
            if (line.front()=='[') {
                top=false;
                finish();
                const auto header=Lower(std::string(line));
                active=!disabled && header.starts_with("[key") && header.ends_with(']');
                if (active) {
                    const auto title=line.substr(4,line.size()-5);
                    const auto label=title.find_first_not_of("_ -\t");
                    control.label=label==title.npos ? line.substr(1,line.size()-2) : title.substr(label);
                    control.source=Utf8(source)+":"+std::to_string(line_number);
                }
                mod=primary && header=="[mod]";
                if (mod) {
                    if (section!=text.npos) editable=false;
                    section=start;
                }
                continue;
            }
            const auto eq=line.find('=');
            if (eq==line.npos) continue;
            const auto key=Lower(std::string(Trim(line.substr(0,eq))));
            const auto value=Trim(line.substr(eq+1));
            if (key=="api" && Lower(std::string(value)).starts_with("azlua")) editable=false;
            if (active && !value.empty()) {
                if (key=="key" || key=="back") {
                    const bool reverse=key=="back";
                    if (!bindings.emplace(reverse,Lower(std::string(value))).second) continue;
                    auto& list=reverse ? control.reverse : control.keys;
                    if (!list.empty()) list+=" / ";
                    list+=value;
                } else if (key=="type") control.type=value;
                else if (key=="condition") control.condition=value;
                else if (key.starts_with('$')) {
                    if (!control.values.empty()) control.values+=", ";
                    control.values+=line;
                }
            }
            if (!primary || (!top && !mod)) continue;
            if (key=="enabled") {
                if (at!=text.npos || value.empty()) { editable=false; continue; }
                const auto flag=Lower(std::string(value));
                enabled=flag!="false" && flag!="0" && flag!="no" && flag!="off";
                if (enabled && flag!="true" && flag!="1" && flag!="yes" && flag!="on") editable=false;
                at=static_cast<std::size_t>(value.data()-text.data());
                length=value.size();
            } else if (key=="name") name=value;
            else if (key=="author") author=value;
            else if (key=="version") version=value;
        }
        finish();
    }
    void Set(const fs::path& folder, bool on) {
        if (!editable) throw Error::Unsupported;
        const std::string value=on ? "1" : "0";
        if (at!=text.npos) text.replace(at,length,value);
        else {
            const std::string eol=text.find("\r\n")==text.npos ? "\n" : "\r\n";
            const std::string field="enabled="+value+eol;
            if (section==text.npos) text.insert(bom,"[mod]"+eol+field);
            else text.insert(section,(section && text[section-1]!='\n' ? eol : "")+field);
        }
        ReliableStorage files(folder.native());
        if (!files.WriteAtomic(L"mod.ini",std::as_bytes(std::span(text)))) throw Error::File;
    }
};
Metadata Inspect(const fs::path& folder, const fs::path& copy_to={}) {
    CheckParents(folder);
    Metadata meta;
    bool has_ini{};
    std::uint64_t total{};
    std::size_t count{};
    for (const auto& entry : fs::recursive_directory_iterator(folder)) {
        const auto& path=entry.path();
        CheckPath(path);
        const auto rel=path.lexically_relative(folder);
        if (++count>kMaximumZipEntries || !ValidatePluginPackageRelativePath(Utf8(rel)).Ok())
            throw Error::Unsupported;
        if (entry.is_directory()) continue;
        if (!entry.is_regular_file()) throw Error::Unsupported;
        const auto ext=Lower(Utf8(path.extension()));
        static constexpr std::string_view types[]{
            ".ini",".dds",".buf",".ib",".vb",".bin",".fmt",".png",".jpg",".jpeg",".webp",
            ".json",".txt",".md",".cfg",".hlsl",".ps",".vs",".toml",".tga",".bmp",".gif"};
        const auto bytes=entry.file_size();
        if (std::ranges::find(types,ext)==std::end(types) ||
            bytes>kMaximumZipBytes-total) throw Error::Unsupported;
        total+=bytes;
        if (ext==".ini" && Lower(Utf8(path.filename()))!="desktop.ini") {
            has_ini=true;
            const bool primary=Lower(Utf8(rel))=="mod.ini";
            ReliableStorage files(folder.native());
            const auto read=files.Read(rel.native(),primary ? 1024*1024 : kMaximumZipBytes);
            if (!read) throw Error::File;
            if (!read.bytes.empty()) {
                std::string_view data(reinterpret_cast<const char*>(read.bytes.data()),read.bytes.size());
                if (primary) {
                    meta.text=data;
                    data=meta.text;
                }
                meta.Parse(data,rel,primary);
            }
        }
        if (!copy_to.empty()) {
            fs::create_directories((copy_to/rel).parent_path());
            fs::copy_file(path,copy_to/rel);
        }
    }
    if (!has_ini) throw Error::Unsupported;
    return meta;
}
void Scan(Library& library,const fs::path& repo) {
    std::vector<Entry> entries;
    if (fs::exists(repo)) {
        CheckParents(repo);
        for (const auto& item:fs::directory_iterator(repo)) {
            if (!item.is_directory()) continue;
            const auto name=item.path().filename();
            Entry entry{name,Utf8(name)};
            if (SafeName(name)) {
                try {
                    auto info=Inspect(item.path());
                    if (!info.name.empty()) entry.name=info.name;
                    entry.author=info.author;
                    entry.version=info.version;
                    entry.enabled=info.enabled;
                    entry.editable=info.editable;
                    entry.controls=std::move(info.controls);
                } catch (Error) { /* retain unsupported packages as read-only entries */ }
                catch (const fs::filesystem_error&) {}
            }
            entries.push_back(std::move(entry));
        }
    }
    std::ranges::sort(entries,{},&Entry::folder);
    library.local=std::move(entries);
    library.scanned=true;
}
struct Staging {
    fs::path path;
    explicit Staging(const fs::path& parent) {
        GUID id{};
        wchar_t text[40]{};
        if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,text,40)) throw Error::File;
        path=parent/(std::wstring(L".cabbird-mod-")+text);
        if (!fs::create_directory(path)) throw Error::File;
    }
    ~Staging() {
        std::error_code ignored;
        if (!path.empty()) fs::remove_all(path,ignored);
    }
    void Publish(const fs::path& source,const fs::path& destination) {
        // Do not replace a package created by the manager since we checked.
        if (!MoveFileW(source.c_str(),destination.c_str()))
            throw fs::exists(destination) ? Error::Duplicate : Error::File;
        if (source==path) path.clear();
    }
};
void Import(const fs::path& repo,const fs::path& source) {
    CheckParents(source);
    const bool zip=fs::is_regular_file(source);
    auto name=zip ? source.stem() : source.filename();
    if (!SafeName(name)) throw Error::Unsupported;
    Staging stage(repo.parent_path());
    auto folder=stage.path;
    if (zip) {
        if (Lower(Utf8(source.extension()))!=".zip" || !ExtractZip(source,folder).Ok()) throw Error::Archive;
        // Drop a single ZIP wrapper, keeping all siblings when it is a multi-folder package.
        const auto first=fs::directory_iterator(folder);
        if (first!=fs::directory_iterator{} && first->is_directory()) {
            const auto child=first->path();
            auto next=first;
            if (++next==fs::directory_iterator{}) {
                folder=child;
                name=folder.filename();
            }
        }
    } else {
        for (auto ancestor=stage.path.parent_path(); !ancestor.empty(); ancestor=ancestor.parent_path()) {
            if (fs::equivalent(source,ancestor)) throw Error::Unsupported;
            if (ancestor==ancestor.root_path()) break;
        }
        Inspect(source,folder);
    }
    if (!SafeName(name)) throw Error::Unsupported;
    if (fs::exists(repo/name)) throw Error::Duplicate;
    auto info=Inspect(folder);
    info.Set(folder,false);
    stage.Publish(folder,repo/name);
}
void Export(const fs::path& repo,const fs::path& destination,Library& library) {
    CheckParents(destination);
    if (fs::exists(destination/L"Mods")) throw Error::Duplicate;
    for (auto p=destination; !p.empty(); p=p.parent_path()) {
        if (fs::exists(repo) && fs::equivalent(repo,p)) throw Error::Unsupported;
        if (p==p.root_path()) break;
    }
    Scan(library,repo);
    Staging stage(destination);
    bool any{};
    for (const auto& entry:library.local) {
        if (!entry.enabled || !entry.editable) continue;
        const auto info=Inspect(repo/entry.folder,stage.path/entry.folder);
        if (!info.enabled || !info.editable) throw Error::Unsupported;
        any=true;
    }
    if (!any) throw Error::Empty;
    stage.Publish(stage.path,destination/L"Mods");
}

// The launcher only fetches catalog metadata on demand. Links are rebuilt from
// numeric IDs; author-supplied HTML and arbitrary URLs never become commands.
std::string PlainText(std::string_view text) {
    std::string out;
    bool tag{};
    for (char c:text) {
        if (c=='<') tag=true;
        else if (tag && c=='>') { tag=false; out+=' '; }
        else if (!tag && static_cast<unsigned char>(c)>=32) out+=c;
    }
    return std::string(Trim(out));
}
std::string Plain(const Json& record,const char* key) {
    const auto it=record.find(key);
    if (it==record.end() || !it->is_string()) return {};
    return PlainText(it->get_ref<const std::string&>());
}
std::uint64_t Number(const Json& row,const char* key) {
    const auto it=row.find(key);
    return it!=row.end() && it->is_number_unsigned() ? it->get<std::uint64_t>() : 0;
}
bool Visible(const Json& record) {
    if (!record.is_object() || record.value("_bIsTrashed",false) ||
        record.value("_bIsWithheld",false) || record.value("_bIsPrivate",false)) return false;
    const auto game=record.find("_aGame");
    return game==record.end() || Number(*game,"_idRow")==26516;
}
void Browse(Library& library,const Request& request,const Fetch& fetch) {
    const auto id=request.number;
    if (!id || !fetch) throw Error::Network;
    const bool index=request.action==Action::Catalog;
    const auto url="https://gamebanana.com/apiv11/Mod/"+(index
        ? "Index?_aFilters[Generic_Game]=26516&_nPerpage=50&_nPage="+std::to_string(id)
        : std::to_string(id)+"/ProfilePage");
    const auto data=Json::parse(fetch(url),nullptr,false);
    if (!data.is_object() || data.contains("_sErrorCode")) throw Error::Network;
    if (index) {
        const auto records=data.find("_aRecords");
        if (records==data.end() || !records->is_array() || records->size()>50) throw Error::Network;
        std::vector<Item> mods;
        std::set<std::uint64_t> seen;
        for (const auto& row:*records) {
            const auto key=Number(row,"_idRow");
            if (!key || !Visible(row) || !seen.insert(key).second) continue;
            Item mod{key,Plain(row,"_sName"),{},Plain(row,"_sVersion")};
            if (const auto author=row.find("_aSubmitter");author!=row.end()) mod.author=Plain(*author,"_sName");
            for (const char* section : {"_aRootCategory","_aSubCategory","_aCategory"}) {
                const auto it=row.find(section);
                if (it==row.end()) continue;
                const auto name=Plain(*it,"_sName");
                if (name.empty() || mod.category.find(name)!=std::string::npos) continue;
                if (!mod.category.empty()) mod.category+=" / ";
                mod.category+=name;
            }
            mod.obsolete=row.value("_bIsObsolete",false);
            if (!mod.name.empty()) mods.push_back(std::move(mod));
        }
        const auto metadata=data.value("_aMetadata",Json::object());
        const auto total=Number(metadata,"_nRecordCount");
        library.has_next=!records->empty() && !metadata.value("_bIsComplete",false) &&
            (total ? (total-1)/50>=id : records->size()==50);
        library.page=id;
        library.online=std::move(mods);
        library.detail=0;
        library.variants.clear();
        library.requirements.clear();
        library.description.clear();
        return;
    }
    if (!Visible(data) || !data.contains("_aGame") || Number(data,"_idRow")!=id) throw Error::Network;
    std::vector<Variant> files;
    if (const auto list=data.find("_aFiles");list!=data.end() && list->is_array()) {
        for (const auto& row:*list) {
            const auto key=Number(row,"_idRow");
            if (!key) continue;
            Variant file{key,Number(row,"_nFilesize"),Plain(row,"_sFile"),Plain(row,"_sDescription")};
            const auto name=Lower(file.name);
            file.downloadable=(name.ends_with(".zip") || name.ends_with(".7z") || name.ends_with(".rar")) &&
                row.value("_sDownloadUrl",std::string{})=="https://gamebanana.com/dl/"+std::to_string(key) &&
                !row.value("_bIsArchived",false);
            files.push_back(std::move(file));
        }
    }
    std::vector<std::string> requirements;
    if (const auto list=data.find("_aRequirements");list!=data.end() && list->is_array()) {
        for (const auto& row:*list) {
            auto text=row.is_string() ? PlainText(row.get_ref<const std::string&>()) : Plain(row,"_sName");
            if (!text.empty() && std::ranges::find(requirements,text)==requirements.end())
                requirements.push_back(std::move(text));
        }
    }
    library.requirements=std::move(requirements);
    library.description=Plain(data,"_sText");
    library.detail=id;
    library.variants=std::move(files);
}
} // namespace

void Apply(Library& library,const fs::path& root,const Request& request,const Fetch& fetch) {
    library.last=request.action;
    library.error=Error::None;
    const bool online=request.action==Action::Catalog || request.action==Action::Detail;
    try {
        if (online) return Browse(library,request,fetch);
        const auto repo=Repository(root,request.action==Action::Import || request.action==Action::OpenFolder);
        switch (request.action) {
        case Action::OpenFolder:
            if (reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",repo.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                throw Error::File;
            break;
        case Action::Import: Import(repo,request.path); break;
        case Action::Export: Export(repo,request.path,library); return;
        case Action::Enable:
        case Action::Disable: {
            if (!SafeName(request.path)) throw Error::File;
            const auto folder=repo/request.path;
            auto info=Inspect(folder);
            info.Set(folder,request.action==Action::Enable);
            break;
        }
        case Action::Refresh: break;
        default: return;
        }
        Scan(library,repo);
    } catch (Error e) { library.error=e; }
    catch (const std::exception&) { library.error=online ? Error::Network : Error::File; }
}
} // namespace cabbird::launcher::mods
