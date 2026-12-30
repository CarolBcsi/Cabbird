// SPDX-License-Identifier: AGPL-3.0-only
#include "delivery.hpp"
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <cwchar>
#include <vector>

namespace feedback {
namespace {
struct Handle {
    HANDLE h{INVALID_HANDLE_VALUE};
    Handle()=default;
    Handle(const Handle&)=delete;
    ~Handle() { if (*this) CloseHandle(h); }
    explicit operator bool() const { return h && h!=INVALID_HANDLE_VALUE; }
};
bool Regular(const fs::path& p,bool dir) {
    const DWORD a=GetFileAttributesW(p.c_str());
    return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_REPARSE_POINT) &&
           bool(a&FILE_ATTRIBUTE_DIRECTORY)==dir;
}
fs::path GitHubCli() {
    PWSTR folder{};
    if (FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFiles,0,nullptr,&folder))) return {};
    struct Free { PWSTR p; ~Free(){CoTaskMemFree(p);} } free{folder};
    const auto root=fs::path(folder)/L"GitHub CLI";
    const auto exe=root/L"gh.exe";
    if (Regular(root,true) && Regular(exe,false)) return exe;
    return {};
}

// Retain the desktop user's configured login, never accept a token supplied
// to the game by its launcher. Disable interactive prompts and update checks.
std::vector<wchar_t> ChildEnvironment() {
    std::vector<std::wstring> rows{
        L"GH_PROMPT_DISABLED=1",L"GH_NO_UPDATE_NOTIFIER=1",L"GH_NO_EXTENSION_UPDATE_NOTIFIER=1"};
    for (const auto* key : {L"APPDATA",L"LOCALAPPDATA",L"PROGRAMDATA",L"ProgramFiles",L"SystemRoot",
                            L"TEMP",L"TMP",L"USERPROFILE",L"USERNAME",L"COMPUTERNAME",L"WINDIR"}) {
        auto n=GetEnvironmentVariableW(key,nullptr,0);
        if (!n) continue;
        std::wstring value(n,0);
        auto got=GetEnvironmentVariableW(key,value.data(),n);
        if (!got || got>=n) continue;
        value.resize(got);
        rows.push_back(std::wstring(key)+L"="+value);
    }
    std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return _wcsicmp(a.c_str(),b.c_str())<0;});
    std::vector<wchar_t> block;
    for (const auto& row:rows) block.insert(block.end(),row.c_str(),row.c_str()+row.size()+1);
    block.push_back(0);
    return block;
}
bool Temporary(Handle& file,const fs::path& directory,const wchar_t* suffix,SECURITY_ATTRIBUTES& sa) {
    auto name=L"transmit-"+std::to_wstring(GetCurrentProcessId())+L"-"+
              std::to_wstring(GetTickCount64())+suffix;
    file.h=CreateFileW((directory/name).c_str(),GENERIC_READ|GENERIC_WRITE,0,&sa,CREATE_NEW,
        FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    return bool(file);
}
bool Rewind(Handle& file) { return SetFilePointerEx(file.h,{},nullptr,FILE_BEGIN)!=FALSE; }

struct Attributes {
    std::vector<std::byte> bytes;
    LPPROC_THREAD_ATTRIBUTE_LIST list{};
    ~Attributes() { if (list) DeleteProcThreadAttributeList(list); }
    bool Set(HANDLE (&handles)[3]) {
        SIZE_T count{};
        InitializeProcThreadAttributeList(nullptr,1,0,&count);
        if (!count) return false;
        bytes.resize(count);
        auto data=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(bytes.data());
        if (!InitializeProcThreadAttributeList(data,1,0,&count)) return false;
        list=data;
        return UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles,sizeof(handles),
                                         nullptr,nullptr)!=FALSE;
    }
};
} // namespace

bool Installed() noexcept {
    try { return !GitHubCli().empty(); } catch (...) { return false; }
}
Receipt CheckReceipt(std::string_view result) {
    while (!result.empty() && (result.back()=='\n'||result.back()=='\r')) result.remove_suffix(1);
    if (!result.starts_with(Issues)) return {};
    auto number=result.substr(Issues.size());
    if (number.size()<2 || number.size()>17 || number[0]!='/' || number[1]=='0' ||
        number.find_first_not_of("0123456789",1)!=number.npos) return {};
    return {Outcome::Sent,std::string(result)};
}
bool Browser(const std::string& url) noexcept {
    try {
        const std::string_view s=url;
        const auto path=s.substr((std::min)(s.size(),Issues.size()));
        if (!s.starts_with(Issues) ||
            !(path.starts_with("/new?template=bug_report.md&title=") ||
              path.starts_with("/new?template=feature_request.md&title=")) ||
            path.size()>800 || path.find_first_not_of(
                "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789%.-_",
                path.find("&title=")+7)!=path.npos) return false;
        const std::wstring wide(s.begin(),s.end());
        return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",wide.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32;
    } catch (...) { return false; }
}

struct Delivery::Process {
    Handle child,output;
    ULONGLONG start{};
};
Delivery::Delivery()=default;
Delivery::~Delivery()=default;

bool Delivery::Start(const Report& report,const fs::path& state) {
    if (process_) return false;
    const auto exe=GitHubCli();
    auto dir=state.lexically_normal();
    if (!dir.has_filename()) dir=dir.parent_path();
    if (exe.empty() || !dir.is_absolute() || dir.filename()!=L"carolbcsi.player-feedback") return false;
    fs::create_directories(dir);
    if (!Regular(dir,true)) return false;
    const auto data=report.Payload();
    if (data.empty() || data.size()>65536) return false;
    auto proc=std::make_unique<Process>();
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    Handle input,errors;
    if (!Temporary(input,dir,L".in",sa) || !Temporary(proc->output,dir,L".out",sa)) return false;
    errors.h=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
    DWORD count{};
    if (!errors || !WriteFile(input.h,data.data(),static_cast<DWORD>(data.size()),&count,nullptr) ||
        count!=data.size() || !Rewind(input)) return false;

    HANDLE pass[]{input.h,proc->output.h,errors.h};
    Attributes attrs;
    if (!attrs.Set(pass)) return false;
    STARTUPINFOEXW info{};
    info.lpAttributeList=attrs.list;
    auto& si=info.StartupInfo;
    si.cb=sizeof(info);
    si.dwFlags=STARTF_USESTDHANDLES;
    si.hStdInput=input.h;
    si.hStdOutput=proc->output.h;
    si.hStdError=errors.h;
    // No shell, token, user input, repository lookup or game handle in argv.
    wchar_t args[]=L"gh.exe api --hostname github.com --method POST --input - --jq .html_url repos/CarolBcsi/Cabbird/issues";
    PROCESS_INFORMATION pi{};
    auto environment=ChildEnvironment();
    proc->start=GetTickCount64();
    if (!CreateProcessW(exe.c_str(),args,nullptr,nullptr,TRUE,
            CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT|CREATE_UNICODE_ENVIRONMENT,
            environment.data(),exe.parent_path().c_str(),&si,&pi)) return false;
    CloseHandle(pi.hThread);
    proc->child.h=pi.hProcess;
    SetHandleInformation(proc->output.h,HANDLE_FLAG_INHERIT,0);
    process_=std::move(proc);
    return true;
}

std::optional<Receipt> Delivery::Poll() noexcept {
    if (!process_) return Receipt{Outcome::Unavailable,{}};
    const DWORD wait=WaitForSingleObject(process_->child.h,0);
    if (wait==WAIT_TIMEOUT && GetTickCount64()-process_->start<45000) return std::nullopt;
    auto proc=std::move(process_);
    if (wait==WAIT_TIMEOUT) TerminateProcess(proc->child.h,ERROR_TIMEOUT);
    DWORD code{},count{};
    std::array<char,256> output{};
    if (wait!=WAIT_OBJECT_0 || !GetExitCodeProcess(proc->child.h,&code) || code!=0 ||
        !Rewind(proc->output) || !ReadFile(proc->output.h,output.data(),static_cast<DWORD>(output.size()),&count,nullptr)
        || count==output.size()) return Receipt{};
    try { return CheckReceipt({output.data(),count}); } catch (...) { return Receipt{}; }
}
} // namespace feedback
