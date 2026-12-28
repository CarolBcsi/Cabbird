#pragma once
// User-requested local exports. Clipboard and PNG rendering adapted from Stars426 (#382).
std::string PluginStateDirectoryString(const CabbirdPluginStateServiceV1* state) {
    if (!state || !state->directory) return {};
    std::size_t size{};
    auto status = state->directory(state->user, nullptr, &size);
    if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) return {};
    std::string directory(size, '\0');
    if (!Succeeded(state->directory(state->user, directory.data(), &size))) return {};
    while (!directory.empty() && directory.back() == '\0') directory.pop_back();
    return directory;
}

std::string PathUtf8(const std::filesystem::path& path) {
    const auto bytes = path.u8string();
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

bool CopyClipboardUtf8(std::string_view utf8) noexcept {
    if (utf8.empty() || utf8.size() > 0x7FFFFFFFu) return false;
    try {
        const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
        if (length <= 0) return false;
        HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, (static_cast<std::size_t>(length) + 1u) * sizeof(wchar_t));
        if (!block) return false;
        auto* wide = static_cast<wchar_t*>(GlobalLock(block));
        if (!wide) { GlobalFree(block); return false; }
        MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide, length);
        wide[length] = L'\0';
        GlobalUnlock(block);
        if (!OpenClipboard(nullptr)) { GlobalFree(block); return false; }
        EmptyClipboard();
        if (!SetClipboardData(CF_UNICODETEXT, block)) {
            CloseClipboard();
            GlobalFree(block);
            return false;
        }
        CloseClipboard();
        return true;
    } catch (...) { return false; }
}

std::wstring WideFromUtf8(std::string_view text) {
    if (text.empty()) return {};
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) return {};
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
    return wide;
}

// Rasterizes the daily summary into a shareable vertical PNG with GDI+.
bool SaveDailyCardPng(const std::filesystem::path& path, std::string_view title, std::string_view body) {
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token{};
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) return false;
    bool ok{};
    try {
        constexpr int width = 720, height = 470;
        Gdiplus::Bitmap bitmap(width, height, PixelFormat32bppARGB);
        if (bitmap.GetLastStatus() == Gdiplus::Ok) {
            Gdiplus::Graphics graphics(&bitmap);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
            Gdiplus::LinearGradientBrush background(Gdiplus::Rect(0, 0, width, height),
                Gdiplus::Color(255, 22, 54, 82), Gdiplus::Color(255, 36, 99, 112), 62.0f);
            graphics.FillRectangle(&background, 0, 0, width, height);
            Gdiplus::SolidBrush white(Gdiplus::Color(255, 244, 247, 255));
            Gdiplus::SolidBrush accent(Gdiplus::Color(180, 255, 220, 150));
            const auto titleWide = WideFromUtf8(title);
            Gdiplus::Font titleFont(L"Microsoft YaHei", 32.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
            graphics.DrawString(titleWide.c_str(), static_cast<INT>(titleWide.size()), &titleFont,
                Gdiplus::PointF(44.0f, 26.0f), &white);
            graphics.FillRectangle(&accent, 44, 88, 90, 3);
            const auto bodyWide = WideFromUtf8(body);
            Gdiplus::Font bodyFont(L"Microsoft YaHei", 21.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
            Gdiplus::StringFormat format;
            format.SetTrimming(Gdiplus::StringTrimmingWord);
            const Gdiplus::RectF layout(44.0f, 112.0f, width - 88.0f, height - 150.0f);
            graphics.DrawString(bodyWide.c_str(), static_cast<INT>(bodyWide.size()), &bodyFont,
                layout, &format, &white);
            CLSID png{};
            UINT count{}, bytes{};
            Gdiplus::GetImageEncodersSize(&count, &bytes);
            std::vector<BYTE> encoders(bytes);
            bool found{};
            if (bytes && Gdiplus::GetImageEncoders(count, bytes,
                    reinterpret_cast<Gdiplus::ImageCodecInfo*>(encoders.data())) == Gdiplus::Ok) {
                auto* infos = reinterpret_cast<Gdiplus::ImageCodecInfo*>(encoders.data());
                for (UINT i = 0; i < count; ++i)
                    if (std::wcscmp(infos[i].MimeType, L"image/png") == 0) {
                        png = infos[i].Clsid;
                        found = true;
                        break;
                    }
            }
            if (found) ok = bitmap.Save(path.wstring().c_str(), &png, nullptr) == Gdiplus::Ok;
        }
    }
    catch (...) { ok=false; }
    Gdiplus::GdiplusShutdown(token);
    return ok;
}


// A player can explicitly save their closed days. The live index remains
// authoritative for deleted dates, account ownership and upload acknowledgements.
bool JournalArchive(Context& c, const Context::Export& job, std::vector<std::string>& found) {
    const auto key=PlayerKey(c,job.owner);
    std::map<std::string,skd_share::Delivery> receipts;
    {
        std::scoped_lock lock(c.mutex);
        if (c.account!=job.owner || c.waiting || c.history.remaining || c.deleteStatus==1) return false;
        receipts=c.history.deliveries;
    }
    for (const auto& [date,receipt]:receipts) {
        for (const bool detail:{false,true}) {
            const auto file=HistoryPath(key,date,detail);
            const auto archive="saved-"+file;
            if (job.kind==6 && std::ranges::find(job.missing,file)==job.missing.end()) continue;
            std::string bytes;
            const auto current=ReadState(c.storage,file,bytes);
            if (job.kind!=4 && current!=StateRead::Missing) continue;
            const auto& source=job.kind==4 ? file : archive;
            const auto status=job.kind==4 ? current : ReadState(c.storage,source,bytes);
            if (status==StateRead::Missing && (detail || job.kind==5)) continue;
            if (status!=StateRead::Present) return false;
            DailyRecords page, extra;
            auto doc=ArchiveDocument(bytes);
            if (!ReadSegments(c,source,page,doc)) return false;
            if (detail) {
                if (doc.at("version")!=1 || doc.at("day")!=date ||
                    !LoadLedger(page,doc.at("ledger").get_ref<const std::string&>()) ||
                    !LoadNormalCaptures(page,doc.at("normal").get_ref<const std::string&>()) ||
                    !LoadEggCaptures(page,doc.at("eggs").get_ref<const std::string&>()) ||
                    !LoadNormalCaptures(extra,doc.at("unknown").get_ref<const std::string&>()) ||
                    page.ledger.date!=date || page.normalDate!=date || page.eggDate!=date || extra.normalDate!=date)
                    return false;
            } else if (!skd_share::ParseDay(date,doc,skd_share::Receipt(receipt))) return false;
            if (job.kind!=5) {
                {
                    std::scoped_lock lock(c.mutex);
                    if (c.account!=job.owner || !c.history.days.contains(date) || c.deleteStatus==1) return false;
                }
                DailyRecords::Segments parts{};
                if (job.kind==4) {
                    std::string old;
                    const auto prior=ReadState(c.storage,archive,old);
                    if (prior==StateRead::Failed) return false;
                    if (prior==StateRead::Present) {
                        auto saved=ArchiveDocument(old);
                        if (!ReadSegments(c,archive,extra,saved)) return false;
                        parts=extra.segments;
                    }
                }
                if (!Succeeded(WritePlayer(c,job.kind==4 ? archive : file,parts,ArchiveBytes(doc.dump())))) return false;
            }
            found.push_back(file);
        }
    }
    return job.kind!=6 || found.size()==job.missing.size();
}

void RunExport(Context& c,const Context::Export& job) noexcept {
    bool ok{};
    std::string notice;
    std::vector<std::string> found;
    try {
        if (job.kind>=4) {
            ok=JournalArchive(c,job,found);
            notice=std::to_string(found.size());
        } else {
            std::string bytes;
            {
                std::scoped_lock lock(c.mutex);
                if (job.owner==c.account && job.day==c.ledger.date && !c.waiting) {
                    if (job.kind==1) bytes=skd_export::TodayJson(c.ledger,c.normalCaptures,c.eggCaptures,c.unknownCaptures);
                    if (job.kind==2) bytes=skd_export::TodayCsv(c.ledger,c.normalCaptures,c.eggCaptures,c.unknownCaptures);
                    if (job.kind==3) bytes=job.message;
                }
            }
            if (!bytes.empty()) {
                const auto file="daily-export-"+job.day+"-"+std::to_string(GetTickCount64())+
                    (job.kind==1 ? ".json" : job.kind==2 ? ".csv" : ".png");
                notice=file;
                if (!c.stateDirectory.empty()) {
                    const auto folder=std::filesystem::path(std::u8string(
                        reinterpret_cast<const char8_t*>(c.stateDirectory.data()),c.stateDirectory.size()));
                    notice=PathUtf8(folder/file);
                    if (job.kind==3) ok=SaveDailyCardPng(folder/file,job.title,bytes);
                }
                if (job.kind<3) ok=Succeeded(c.storage->write_atomic(c.storage->user,StringView(file),
                    {reinterpret_cast<const std::uint8_t*>(bytes.data()),bytes.size()}));
            }
        }
    } catch (...) {}
    std::scoped_lock lock(c.mutex);
    c.exporting=false;
    if (c.account!=job.owner) return;
    c.exportSuccess=ok;
    c.exportKind=job.kind;
    c.exportNotice=ok ? std::move(notice) : "-";
    if (ok && job.kind==5) c.restoreCandidates=std::move(found);
}
