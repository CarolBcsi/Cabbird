// Included by RouteCapture/capture.cpp in the WorkKibo build: the tabs of its window.
std::string JobName(const Localizer& text, int job) {
    switch (job) {
    case 1: return text.Text("work.job.1", "Fire");
    case 2: return text.Text("work.job.2", "Handcraft");
    case 3: return text.Text("work.job.3", "Logging");
    case 4: return text.Text("work.job.4", "Element");
    case 5: return text.Text("work.job.5", "Farming");
    case 6: return text.Text("work.job.6", "Watering");
    case 7: return text.Text("work.job.7", "Mining");
    case 9: return text.Text("work.job.9", "Care");
    case 11: return text.Text("work.job.11", "Forging");
    default: return std::to_string(job);
    }
}

std::string JobPlaces(const Localizer& text, int job) {
    switch (job) {
    case 1: return text.Text("work.place.1", "furnace, cooking pot");
    case 2: return text.Text("work.place.2", "workbench, spinning wheel, tannery, mill");
    case 3: return text.Text("work.place.3", "orchard");
    case 4: return text.Text("work.place.4", "resonance table, element furnace, altar, alchemy");
    case 5: return text.Text("work.place.5", "farm lodge: sowing and harvest");
    case 6: return text.Text("work.place.6", "farm lodge: watering");
    case 7: return text.Text("work.place.7", "mines");
    case 9: return text.Text("work.place.9", "hatchery, feeder");
    case 11: return text.Text("work.place.11", "forge");
    default: return {};
    }
}

void DrawWork(Context& c, const Json& snap) {
    auto& s = c.settings;
    const bool running = c.enabled_ui;
    const auto picks = s.workPicks;
    Text(c, c.w.Text("work.conflict", "Stop other capture and kill plugins before starting"));
    // The world level the ranges are for: read from the game, or set by hand.
    const int detected = std::clamp(static_cast<int>(Num(snap, "worldLevel")), 0, 7);
    const int world = s.workWorld ? s.workWorld : std::clamp(detected, 1, 4);
    const auto tier = [](int value) { return value >= 4 ? std::string("4-7") : std::to_string(value); };
    Text(c, c.w.Text("set.work_world", "Highest world level unlocked"));
    SameLine(c);
    if (Selected(c, c.w.Text("work.world_auto", "Automatic") + "##work-world0", s.workWorld == 0)) s.workWorld = 0;
    for (int value = 1; value <= 4; ++value) {
        SameLine(c);
        if (Selected(c, tier(value) + "##work-world" + std::to_string(value), s.workWorld == value)) s.workWorld = value;
    }
    if (!s.workWorld)
        Text(c, detected ? c.w.Format("work.world_found", "Detected: world {0}", {std::to_string(detected)})
                         : c.w.Text("work.world_unknown", "Not detected yet, counted as world 1: enter the open world, or pick it yourself"));
    NumberField(c, c.w.Text("set.work_min", "Work score to reach"), s.workMinScore, 0, 100);
    Check(c, c.w.Text("set.work_release", "Release those below it (cannot be undone)"), s.workRelease);
    Check(c, c.w.Text("set.upkeep_preview", "Preview release and card crafting only"), s.upkeepPreview);
    if (s.workRelease) {
        Text(c, c.w.Text("set.work_keep_rank", "Aptitude kept below the score"));
        DrawKeepRank(c, s.workKeepRank);
        Check(c, c.w.Text("set.work_keep_special", "Keep special individuals"), s.workKeepSpecial);
        SameLine(c);
        Check(c, c.w.Text("set.work_keep_rare", "Keep rare species"), s.workKeepRare);
        Check(c, c.w.Text("set.work_keep_fruit", "Keep fruit-fed kibo"), s.workKeepFruit);
        Text(c, c.w.Text("work.release_custom", "Release only unprotected catches below the score this run. Locked, working and unread ones are kept"));
    }

    const std::vector<std::int32_t> maps = s.dualMap && Transferable(c.shown.world)
        ? std::vector<std::int32_t>(kRotation.begin(), kRotation.end()) : std::vector<std::int32_t>{c.shown.world};
    const auto here = [&](const route_capture::WorkKibo& row) {
        return std::any_of(maps.begin(), maps.end(), [&](auto map) { return row.Points(map, s.skipBoss != 0) > 0; });
    };
    const auto picked = [&](int pick) { return std::find(s.workPicks.begin(), s.workPicks.end(), pick) != s.workPicks.end(); };
    constexpr std::size_t kShown = 6, kAway = 3;  // the best of each job on this map and on others
    if (running) Text(c, c.w.Text("work.stop_first", "Stop capturing before changing the ticks"));
    // One click for every job: the best kibo here, in place of the ticks so far.
    bool automatic{};
    if (Button(c, c.w.Text("work.auto", "Pick the best for each job") + "##work-auto", !running && c.shown.world_ready)) {
        s.workPicks = route_capture::BestPicks(c.work, maps, s.skipBoss != 0, world, s.workMinScore, kMaximumSpots, kMaximumWorkPicks);
        automatic = true;
        c.work_without.clear();
        for (const auto& row : c.work) {
            if (std::find(c.work_without.begin(), c.work_without.end(), row.job) != c.work_without.end() ||
                std::any_of(s.workPicks.begin(), s.workPicks.end(), [&](int pick) { return pick / route_capture::kWorkPickStep == row.job; }))
                continue;
            c.work_without.push_back(row.job);
        }
    }
    Text(c, c.w.Text("work.auto_hint", "Replaces all picks. Selects top grade for each job, or high grade if no top grade qualifies"));
    if (!c.work_without.empty()) {
        std::string names;
        for (const auto without : c.work_without) names += (names.empty() ? "" : ", ") + JobName(c.text, without);
        Text(c, c.w.Format("work.auto_without", "No good kibo here for: {0}", {names}));
    }
    // One job at a time, with the number of ticked kibo of each.
    std::vector<int> jobs;
    for (const auto& row : c.work)
        if (jobs.empty() || jobs.back() != row.job) jobs.push_back(row.job);
    if (std::find(jobs.begin(), jobs.end(), c.work_job) == jobs.end()) c.work_job = jobs.empty() ? 0 : jobs.front();
    bool first = true;
    for (const int candidate : jobs) {
        if (!first) SameLine(c);
        first = false;
        const auto count = std::count_if(s.workPicks.begin(), s.workPicks.end(),
            [&](int pick) { return pick / route_capture::kWorkPickStep == candidate; });
        const auto title = JobName(c.text, candidate) + (count ? " (" + std::to_string(count) + ")" : "");
        if (Selected(c, title + "##work-job" + std::to_string(candidate), c.work_job == candidate))
            c.work_job = candidate;
    }
    const int job = c.work_job;
    const auto of_job = [job](int pick) { return pick / route_capture::kWorkPickStep == job; };
    if (job) Text(c, c.w.Format("work.job_title", "{0} ({1})", {JobName(c.text, job), JobPlaces(c.text, job)}));
    // The kibo of this map come first; in the rotation those of both maps.
    std::vector<const route_capture::WorkKibo*> mine, away;
    for (const auto& row : c.work) if (row.job == job) (here(row) ? mine : away).push_back(&row);
    const auto reaches = [&](const route_capture::WorkKibo& row) { return row.High(world) >= s.workMinScore; };
    const auto tick = [&](const route_capture::WorkKibo& row) {
        if (reaches(row) && s.workPicks.size() < kMaximumWorkPicks) s.workPicks.push_back(row.Pick());
    };
    const auto shownCount = c.work_all ? mine.size() : std::min(mine.size(), kShown);
    const auto eligible = std::count_if(mine.begin(), mine.begin() + shownCount, [&](const auto* row) { return reaches(*row); });
    const auto top = std::count_if(mine.begin(), mine.end(), [&](const auto* row) { return row->Tier() < 2 && reaches(*row); });
    const auto label = shownCount < mine.size()
        ? c.w.Format("work.first", "Eligible in first {0} ({1})", {std::to_string(shownCount), std::to_string(eligible)})
        : c.w.Format("work.all", "All eligible ({0})", {std::to_string(eligible)});
    if (Button(c, label + "##work-all", !running && eligible)) {
        std::erase_if(s.workPicks, of_job);
        for (std::size_t i{}; i < shownCount; ++i) tick(*mine[i]);
    }
    SameLine(c);
    if (Button(c, c.w.Format("work.top", "Top and high ({0})", {std::to_string(top)}) + "##work-top", !running && top)) {
        std::erase_if(s.workPicks, of_job);
        for (const auto* row : mine) if (row->Tier() < 2) tick(*row);
    }
    if (WindowWidth(c) >= 520) SameLine(c);
    if (Button(c, c.w.Format("work.clear", "Clear {0}", {JobName(c.text, job)}) + "##work-clear",
               !running && std::any_of(s.workPicks.begin(), s.workPicks.end(), of_job)))
        std::erase_if(s.workPicks, of_job);
    SameLine(c);
    if (Button(c, c.w.Text("work.clear_all", "Clear every job") + "##work-clear-all", !running && !s.workPicks.empty())) s.workPicks.clear();
    Check(c, c.w.Text("work.show_all", "Show every kibo"), c.work_all);
    Text(c, c.w.Text("work.tier_hint", "Grades use the midpoint of the base score range. Quick picks replace this job on the active maps"));
    const std::array grades{c.w.Text("work.grade0", "Top"), c.w.Text("work.grade1", "High"),
                            c.w.Text("work.grade2", "Mid"), c.w.Text("work.grade3", "Low")};
    const bool on_map = !mine.empty();
    if (c.shown.world_ready && job && std::none_of(mine.begin(), mine.end(), [&](const auto* row) { return reaches(*row); }))
        Text(c, c.w.Format("work.none_here", "No {0} kibo here can reach {1}. Try another map",
            {JobName(c.text, job), std::to_string(s.workMinScore)}));
    const bool tw = c.text.Locale() == "zh-TW";
    const auto list = [&](const std::vector<const route_capture::WorkKibo*>& rows, std::size_t shown) {
        std::size_t rank{};
        for (const auto* entry : rows) {
            const auto& row = *entry;
            const bool ticked = picked(row.Pick());
            if (rank++ >= shown && !c.work_all && !ticked) continue;
            int on = ticked;
            const auto name = "[" + grades[row.Tier()] + "] " + (tw && !row.name_tw.empty() ? row.name_tw : row.name_zh) +
                              (row.name_ja.empty() ? "" : " (" + row.name_ja + ")");
            if (running) Text(c, ticked ? c.w.Format("work.picked", "Selected · {0}", {name}) :
                                          c.w.Format("work.unpicked", "Not selected · {0}", {name}));
            else Check(c, name + "##work" + std::to_string(row.Pick()), on);
            if (!running && on && !ticked && s.workPicks.size() < kMaximumWorkPicks) s.workPicks.push_back(row.Pick());
            else if (!running && !on && ticked) std::erase(s.workPicks, row.Pick());
            std::string places;
            std::vector<std::int32_t> scenes(kRotation.begin(), kRotation.end());
            for (const auto* of : {&row.points, &row.bosses})
                for (const auto& [map, count] : *of)
                    if (std::find(scenes.begin(), scenes.end(), map) == scenes.end()) scenes.push_back(map);
            for (const auto map : scenes)
                if (const auto count = row.Points(map, false))
                    places += (places.empty() ? "" : ", ") + MapName(c, map) + " x" + std::to_string(count);
            if (row.High(world) < s.workMinScore) places += c.w.Text("work.too_low", " (cannot reach the score)");
            if (row.BossOnly()) places += c.w.Text("work.boss", " (boss)");
            Text(c, "      " + c.w.Format("work.row", "score {0}-{1}  {2}  {3}",
                {std::to_string(row.Low(world)), std::to_string(row.High(world)),
                 row.size == 1 ? c.w.Text("work.size.1", "small") : row.size == 2 ? c.w.Text("work.size.2", "medium")
                     : row.size == 3 ? c.w.Text("work.size.3", "large") : c.w.Text("work.size.4", "huge"), places}));
        }
    };
    // The best few fit the page; every kibo of a job scrolls.
    const bool scroll = c.work_all != 0;
    if (!scroll || cabbird::plugins::BeginResponsiveList(c.ui, "work-list", 1, s.skipBoss ? 100.f : 70.f)) {
        if (on_map) {
            const auto count = std::to_string(mine.size());
            Text(c, maps.size() > 1 ? c.w.Format("work.on_both", "On the two maps ({0})", {count})
                                    : c.w.Format("work.on_map", "On this map ({0})", {count}));
            list(mine, kShown);
            if (!away.empty()) Text(c, c.w.Format("work.off_map", "On other maps ({0})", {std::to_string(away.size())}));
        }
        list(away, on_map ? kAway : kShown);
    }
    if (scroll) c.ui->end_child(c.ui->user);
    if (s.skipBoss) Text(c, c.w.Text("work.skip_boss", "\"Never capture bosses\" is on in the settings, so boss points are left out"));
    Text(c, c.w.Text("work.big", "Large and huge kibo cannot be posted to every building: first-level workshops take small and medium ones"));
    if (picks != s.workPicks) {
        PlanWork(c);
        if (!automatic) c.work_without.clear();  // ticked by hand since
    }
    std::string stops;
    for (const auto map : maps)
        stops += (stops.empty() ? "" : ", ") + MapName(c, map) + " " + std::to_string(StopCount(s, map));
    Text(c, c.w.Format("work.stops", "Stops: {0} (planned again at every start)", {stops}));
}

void DrawWorkOverview(Context& c, const Json& snap) {
    const auto& list = Array(WorkData(snap), "list");
    if (Button(c, c.w.Text("action.reset", "Reset visits and counters"))) c.outbox.push_back({Kind::Reset});
    c.ui->separator(c.ui->user);
    Text(c, c.w.Text("work.results", "Judged captures"));
    if (list.empty()) {
        Text(c, c.w.Text("records.empty", "No records yet"));
        return;
    }
    const auto page = Page(c, "work-results", list.size(), 12);
    for (auto i = page.first; i < page.end; ++i) {
        const auto& row = list[i];
        const auto state = Str(row, "state");
        const auto result = state == "passed" ? c.w.Text("work.state.passed", "At the mark")
              : state == "released" ? c.w.Text("work.state.released", "Released")
              : state == "protected" ? c.w.Format("work.state.protected", "Below, kept: {0}", {Str(row, "reason")})
                                     : c.w.Text("work.state.missed", "Below the mark");
        Text(c, c.w.Format("work.result_row", "{0} · {1} · Score {2} · {3}",
                {Str(row, "name"), JobName(c.text, static_cast<int>(Num(row, "job"))),
                 std::to_string(static_cast<int>(Num(row, "score"))), result}));
    }
}

void DrawWorkSettings(Context& c) {
    auto& s = c.settings;
    Text(c, c.w.Text("work.group.route", "Route"));
    std::uint32_t respawn = static_cast<std::uint32_t>(s.respawnSeconds);
    c.ui->set_next_item_width(c.ui->user, 160);
    c.ui->input_uint32(c.ui->user, StringView(c.w.Text("set.respawn_seconds", "Respawn wait after a round (s)")), &respawn, 30, 60);
    s.respawnSeconds = static_cast<int>(std::min<std::uint32_t>(respawn, 7200));
    NumberField(c, c.w.Text("set.spot_settle_seconds", "Wait for kibo to load (s)"), s.spotSettleSeconds, 2, 60);
    Slider(c, c.w.Text("set.work_land", "Landing time before capturing (s)"), s.spotLandSeconds, 0, 15);
    NumberField(c, c.w.Text("set.spot_radius", "Point scan radius (m)"), s.spotRadius, 5, 500);
    NumberField(c, c.w.Text("set.tp_retries", "Teleports per route stop until arrived"), s.tpRetries, 1, 100);
    Slider(c, c.w.Text("set.tp_retry_gap", "Wait before teleporting again (s)"), s.tpRetryGap, 0, 15);
    Slider(c, c.w.Text("set.tp_delay", "Wait after teleport (s)"), s.tpDelay, 0, 15);
    Slider(c, c.w.Text("set.tp_load_seconds", "Longest wait for the target area to load (s)"), s.tpLoadSeconds, 2, 30);
    const int dual_map = s.dualMap;
    Check(c, c.w.Text("set.dual_map", "Two-map rotation (Sprout Valley and Flis City)"), s.dualMap);
    if (dual_map != s.dualMap && !c.enabled_ui) PlanWork(c);
    if (s.dualMap) {
        NumberField(c, c.w.Text("set.map_settle", "Wait on the new map (s)"), s.mapSettle, 1, 30);
        NumberField(c, c.w.Text("set.map_timeout", "Stop when a change of map takes longer than (s)"), s.mapTimeout, 30, 300);
        Check(c, c.w.Text("set.map_arrive", "After a change of map, make sure the first stop is reached"), s.mapArrive);
    }
    c.ui->separator(c.ui->user);

    Text(c, c.w.Text("work.group.capture", "Capture"));
    Slider(c, c.w.Text("set.spot_stagger", "Delay between batch throws (s)"), s.spotStagger, 0.1f, 10);
    NumberField(c, c.w.Text("set.spot_attempts", "Attempts per target"), s.spotAttempts, 1, 100);
    Check(c, c.w.Text("set.spot_batch", "Batch capture at stops"), s.spotBatch);
    Check(c, c.w.Text("set.verify_capture", "Confirm the capture result"), s.verifyCapture);
    std::uint32_t limit = static_cast<std::uint32_t>(s.captureLimit);
    c.ui->set_next_item_width(c.ui->user, 160);
    c.ui->input_uint32(c.ui->user, StringView(c.w.Text("set.capture_limit", "Captures per run (0 is no limit)")), &limit, 1, 10);
    s.captureLimit = static_cast<int>(std::min<std::uint32_t>(limit, 9999));
    const int skip_boss = s.skipBoss;
    Check(c, c.w.Text("set.skip_boss", "Never capture bosses"), s.skipBoss);
    if (skip_boss != s.skipBoss && !c.enabled_ui) PlanWork(c);
    Check(c, c.w.Text("set.skip_special", "Record specials only (no capture, no kill)"), s.skipSpecial);
    c.ui->separator(c.ui->user);

    Text(c, c.w.Text("group.other", "Other"));
    Check(c, c.w.Text("set.mute_toasts", "Mute game toast popups while capturing"), s.muteToasts);
    Check(c, c.w.Text("set.hide_damage_text", "Hide damage numbers while capturing"), s.hideDamageText);
    Check(c, c.w.Text("set.skip_month_card", "Skip the month card animation and reward window while capturing"), s.skipMonthCard);
    Check(c, c.w.Text("set.small_window", "Windowed 800 x 600 while capturing"), s.smallWindow);
}

template <class Tab>
void DrawWorkTabs(Context& c, const Json& snap, Tab&& tab) {
    tab(c.w.Text("tab.work", "Work kibo"), [&] { DrawWork(c, snap); });
    tab(c.w.Text("tab.overview", "Overview"), [&] { DrawWorkOverview(c, snap); });
    DrawOptions(c, snap, tab, [&] { DrawWorkSettings(c); });
}
