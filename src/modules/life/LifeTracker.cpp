#include "LifeTracker.hpp"

#include <Geode/Geode.hpp>
#include <matjson.hpp>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <sstream>
#include <thread>

namespace reverb::life {
    namespace {
        constexpr int kSchemaVersion = 1;

        int64_t nowUnix() {
            return std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::system_clock::now().time_since_epoch()
            ).count();
        }

        int64_t parseDateDays(std::string const& date) {
            if (date.size() < 10) return -1;
            std::tm tm{};
            std::istringstream ss(date.substr(0, 10));
            char d1 = 0, d2 = 0;
            int y = 0, m = 0, d = 0;
            if (!(ss >> y >> d1 >> m >> d2 >> d)) return -1;
            tm.tm_year = y - 1900;
            tm.tm_mon = m - 1;
            tm.tm_mday = d;
            auto t = std::mktime(&tm);
            if (t == -1) return -1;
            return static_cast<int64_t>(t / 86400);
        }

        void writeJsonAtomic(std::filesystem::path const& path, matjson::Value const& val) {
            std::error_code ec;
            auto tmpPath = path;
            tmpPath += ".tmp";
            {
                std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
                if (!out.is_open()) return;
                out << val.dump(matjson::TAB_INDENTATION);
                out.flush();
                if (!out.good()) return;
            }
            std::filesystem::rename(tmpPath, path, ec);
            if (ec) {
                std::filesystem::copy_file(tmpPath, path, std::filesystem::copy_options::overwrite_existing, ec);
                std::filesystem::remove(tmpPath, ec);
            }
        }
    }

    LifeTracker& LifeTracker::get() {
        static LifeTracker instance;
        return instance;
    }

    double LifeTracker::getActiveSessionDuration() const {
        std::lock_guard lock(m_mutex);
        return m_inLevel ? m_activeSession.durationSec : 0.0;
    }

    std::string LifeTracker::currentDateString() {
        auto t = std::time(nullptr);
        std::tm localTm{};
        #ifdef _WIN32
        localtime_s(&localTm, &t);
        #else
        localtime_r(&t, &localTm);
        #endif
        char buf[16]{};
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", localTm.tm_year + 1900, localTm.tm_mon + 1, localTm.tm_mday);
        return std::string(buf);
    }

    int LifeTracker::currentHour() {
        auto t = std::time(nullptr);
        std::tm localTm{};
        #ifdef _WIN32
        localtime_s(&localTm, &t);
        #else
        localtime_r(&t, &localTm);
        #endif
        return localTm.tm_hour;
    }

    std::string LifeTracker::makeLevelKey(int64_t id, std::string const& name, std::string const& creator) {
        if (id > 0) {
            return "id_" + std::to_string(id);
        }
        // Stable hash fallback for local/editor levels without server IDs
        std::size_t h1 = std::hash<std::string>{}(name);
        std::size_t h2 = std::hash<std::string>{}(creator);
        return "local_" + std::to_string(h1 ^ (h2 << 1));
    }

    void LifeTracker::init(std::filesystem::path const& saveDir) {
        std::lock_guard lock(m_mutex);
        m_saveDir = saveDir;
        std::error_code ec;
        std::filesystem::create_directories(m_saveDir, ec);
        m_dataPath = m_saveDir / "reverb_life.json";
        m_backupPath = m_saveDir / "reverb_life.backup.json";
        m_actionsPath = m_saveDir / "reverb_life_actions.jsonl";
        loadLocked();
        consumePendingActionsLocked();
        evaluateBadgesLocked();
        saveLocked(true);
    }

    void LifeTracker::shutdown() {
        std::lock_guard lock(m_mutex);
        // Apply imports queued by the in-game Life UI before persisting the
        // tracker's in-memory state, otherwise shutdown can overwrite them.
        consumePendingActionsLocked();
        if (m_inLevel) {
            if (m_activeSession.durationSec >= 1.0 || m_activeSession.attempts > 0 || m_activeSession.deaths > 0) {
                m_activeSession.endTime = nowUnix();
                if (m_activeSession.durationSec > m_longestSessionSec) {
                    m_longestSessionSec = m_activeSession.durationSec;
                }
                m_sessions.push_back(m_activeSession);
            }
            m_inLevel = false;
        }
        evaluateBadgesLocked();
        saveLocked(true);
    }

    void LifeTracker::onLevelEnter(
        int64_t levelId,
        std::string const& name,
        std::string const& creator,
        std::string const& difficulty,
        int difficultyRank,
        bool isDemon,
        bool isPlatformer
    ) {
        std::lock_guard lock(m_mutex);
        if (m_inLevel) {
            // Finalize any dangling session first
            if (m_activeSession.durationSec >= 1.0 || m_activeSession.attempts > 0 || m_activeSession.deaths > 0) {
                m_activeSession.endTime = nowUnix();
                m_sessions.push_back(m_activeSession);
            }
        }

        auto key = makeLevelKey(levelId, name, creator);
        int64_t now = nowUnix();
        auto& lvl = m_levels[key];
        if (lvl.key.empty()) {
            lvl.key = key;
            lvl.firstPlayed = now;
        }
        lvl.levelId = levelId;
        if (!name.empty()) lvl.name = name;
        if (!creator.empty()) lvl.creator = creator;
        lvl.difficulty = difficulty;
        lvl.difficultyRank = difficultyRank;
        lvl.isDemon = isDemon;
        lvl.isPlatformer = isPlatformer;
        lvl.lastPlayed = now;
        lvl.sessions += 1;

        m_inLevel = true;
        m_activeLevelKey = key;
        m_activeSession = SessionRecord{};
        m_activeSession.id = "sess_" + std::to_string(now) + "_" + std::to_string(m_sessions.size() + 1);
        m_activeSession.levelKey = key;
        m_activeSession.levelName = lvl.name;
        m_activeSession.startTime = now;
        m_activeSession.endTime = now;
        m_attemptHasDied = false;
        m_attemptHasStarted = false;

        updateStreakLocked(currentDateString());
        evaluateBadgesLocked();
    }

    void LifeTracker::onLevelExit() {
        std::lock_guard lock(m_mutex);
        if (!m_inLevel) return;

        if (m_activeSession.durationSec >= 1.0 || m_activeSession.attempts > 0 || m_activeSession.deaths > 0) {
            m_activeSession.endTime = nowUnix();
            if (m_activeSession.durationSec > m_longestSessionSec) {
                m_longestSessionSec = m_activeSession.durationSec;
            }
            m_sessions.push_back(m_activeSession);
            if (m_sessions.size() > 2500) {
                m_sessions.erase(m_sessions.begin(), m_sessions.begin() + (m_sessions.size() - 2500));
            }
        }
        m_inLevel = false;
        m_activeLevelKey.clear();
        m_attemptHasDied = false;
        m_attemptHasStarted = false;
        evaluateBadgesLocked();
        saveLocked(true);
    }

    void LifeTracker::onAttemptStart(bool isPractice) {
        std::lock_guard lock(m_mutex);
        if (!m_inLevel) return;

        if (m_attemptHasStarted && m_attemptHasDied) {
            // Previous attempt ended in death
            if (auto it = m_levels.find(m_activeLevelKey); it != m_levels.end()) {
                it->second.failedRuns += 1;
            }
        }

        // Respawn is the natural quiet moment to persist, instead of mid-run.
        if (m_dirtySaveAccum >= 12.0) {
            flushPeriodicSaveLocked();
        }

        m_attemptHasStarted = true;
        m_attemptHasDied = false;
        m_totalAttempts += 1;
        m_activeSession.attempts += 1;
        if (m_activeSession.attempts >= 500) {
            m_secretMarathon500 = true;
        }

        auto& day = m_daily[currentDateString()];
        day.date = currentDateString();
        day.attempts += 1;

        if (auto it = m_levels.find(m_activeLevelKey); it != m_levels.end()) {
            it->second.attempts += 1;
            if (isPractice) it->second.practiceAttempts += 1;
            else it->second.normalAttempts += 1;
            it->second.lastPlayed = nowUnix();
        }
        updateStreakLocked(currentDateString());
    }

    void LifeTracker::onPlayerDeath(double percent, bool isPractice) {
        std::lock_guard lock(m_mutex);
        if (!m_inLevel || m_attemptHasDied) return;

        m_attemptHasDied = true;
        m_totalDeaths += 1;
        m_activeSession.deaths += 1;
        m_activeSession.bestPct = std::max(m_activeSession.bestPct, percent);

        auto& day = m_daily[currentDateString()];
        day.date = currentDateString();
        day.deaths += 1;

        if (auto it = m_levels.find(m_activeLevelKey); it != m_levels.end()) {
            it->second.deaths += 1;
            if (isPractice) it->second.bestPracticePct = std::max(it->second.bestPracticePct, percent);
            else it->second.bestNormalPct = std::max(it->second.bestNormalPct, percent);
            it->second.lastPlayed = nowUnix();
        }
    }

    void LifeTracker::onLevelComplete(bool isPractice) {
        std::lock_guard lock(m_mutex);
        if (!m_inLevel) return;

        m_activeSession.bestPct = 100.0;
        if (!isPractice) {
            m_activeSession.completed = true;
            if (m_activeSession.deaths == 0) {
                m_secretFlawlessClear = true;
            }
            if (m_activeSession.attempts <= 1) {
                m_secretOneTap = true;
            }
        }

        if (auto it = m_levels.find(m_activeLevelKey); it != m_levels.end()) {
            it->second.successfulRuns += 1;
            if (isPractice) {
                it->second.bestPracticePct = 100.0;
            } else {
                it->second.bestNormalPct = 100.0;
                it->second.completed = true;
            }
            it->second.lastPlayed = nowUnix();
        }
        evaluateBadgesLocked();
        saveLocked(true);
    }

    void LifeTracker::onActiveGameplayTick(double dt, double currentPercent, bool isPractice) {
        if (dt <= 0.0 || dt > 1.0) return;

        std::lock_guard lock(m_mutex);
        if (!m_inLevel) return;

        m_totalPlaytimeSec += dt;
        m_activeSession.durationSec += dt;
        m_activeSession.endTime = nowUnix();
        m_activeSession.bestPct = std::max(m_activeSession.bestPct, currentPercent);

        if (m_activeSession.durationSec > m_longestSessionSec) {
            m_longestSessionSec = m_activeSession.durationSec;
        }

        m_timeCacheAccum += dt;
        if (m_cachedDate.empty() || m_timeCacheAccum >= 1.0) {
            m_timeCacheAccum = 0.0;
            m_cachedDate = currentDateString();
            m_cachedHour = currentHour();
        }

        m_dailySyncAccum += dt;
        if (m_dailySyncAccum >= 1.0) {
            auto& day = m_daily[m_cachedDate];
            if (day.date.empty()) day.date = m_cachedDate;
            day.playtimeSec += m_dailySyncAccum;
            m_dailySyncAccum = 0.0;
        }

        // Track night owl minutes (00:00 - 04:59 local time)
        if (m_cachedHour >= 0 && m_cachedHour < 5) {
            static double s_nightAccum = 0.0;
            s_nightAccum += dt;
            if (s_nightAccum >= 60.0) {
                int64_t mins = static_cast<int64_t>(s_nightAccum / 60.0);
                m_nightOwlMinutes += mins;
                s_nightAccum -= mins * 60.0;
            }
        }

        if (auto it = m_levels.find(m_activeLevelKey); it != m_levels.end()) {
            it->second.totalPlaytimeSec += dt;
            if (isPractice) {
                it->second.practicePlaytimeSec += dt;
                it->second.bestPracticePct = std::max(it->second.bestPracticePct, currentPercent);
            } else {
                it->second.normalPlaytimeSec += dt;
                it->second.bestNormalPct = std::max(it->second.bestNormalPct, currentPercent);
            }
        }

        // Building the save tree walks every level, day and session on the
        // game thread. Doing that every 12 s mid-run caused a periodic stutter
        // for anyone with a long history, so the regular save now happens at
        // respawn (onAttemptStart). This is only a safety net for very long
        // attempts such as platformer levels.
        m_dirtySaveAccum += dt;
        if (m_dirtySaveAccum >= 120.0) {
            flushPeriodicSaveLocked();
        }
    }

    void LifeTracker::flushPeriodicSaveLocked() {
        m_dirtySaveAccum = 0.0;
        if (m_dailySyncAccum > 0.0) {
            auto& day = m_daily[m_cachedDate.empty() ? currentDateString() : m_cachedDate];
            if (day.date.empty()) day.date = m_cachedDate.empty() ? currentDateString() : m_cachedDate;
            day.playtimeSec += m_dailySyncAccum;
            m_dailySyncAccum = 0.0;
        }
        consumePendingActionsLocked();
        evaluateBadgesLocked();
        if (!m_asyncSaveInFlight.exchange(true)) {
            saveLocked(false, true);
        }
    }

    void LifeTracker::consumePendingActionsLocked() {
        if (m_actionsPath.empty()) return;
        std::error_code ec;
        if (!std::filesystem::exists(m_actionsPath, ec)) return;

        std::ifstream in(m_actionsPath, std::ios::binary);
        if (!in.is_open()) return;
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto res = matjson::parse(line);
            if (res.isErr() || !res.unwrap().isObject()) continue;
            auto obj = res.unwrap();
            auto type = obj["type"].asString().unwrapOrDefault();
            if (type == "setDifficulty") {
                auto key = obj["levelKey"].asString().unwrapOrDefault();
                auto diff = obj["difficulty"].asString().unwrapOrDefault();
                int rank = static_cast<int>(obj["rank"].asInt().unwrapOr(0));
                bool isDemon = obj["isDemon"].asBool().unwrapOr(false);
                if (auto it = m_levels.find(key); it != m_levels.end()) {
                    it->second.manualDifficulty = diff;
                    it->second.difficultyRank = rank;
                    it->second.isDemon = isDemon;
                }
            } else if (type == "toggleShowcase") {
                auto bid = obj["badgeId"].asString().unwrapOrDefault();
                if (!bid.empty()) {
                    auto it = std::find(m_showcaseBadges.begin(), m_showcaseBadges.end(), bid);
                    if (it != m_showcaseBadges.end()) m_showcaseBadges.erase(it);
                    else {
                        if (m_showcaseBadges.size() >= 6) m_showcaseBadges.erase(m_showcaseBadges.begin());
                        m_showcaseBadges.push_back(bid);
                    }
                }
            } else if (type == "import") {
                auto p = obj["path"].asString().unwrapOrDefault();
                if (!p.empty() && std::filesystem::exists(p, ec)) {
                    std::ifstream imp(p, std::ios::binary);
                    std::string content((std::istreambuf_iterator<char>(imp)), std::istreambuf_iterator<char>());
                    if (auto parsed = matjson::parse(content); parsed.isOk()) {
                        writeJsonAtomic(m_dataPath, parsed.unwrap());
                        m_levels.clear();
                        m_daily.clear();
                        m_sessions.clear();
                        m_badges.clear();
                        m_showcaseBadges.clear();
                        loadLocked();
                    }
                }
            }
        }
        in.close();
        std::filesystem::remove(m_actionsPath, ec);
    }

    void LifeTracker::setManualDifficulty(std::string const& levelKey, std::string const& difficulty, int rank, bool isDemon) {
        std::lock_guard lock(m_mutex);
        if (auto it = m_levels.find(levelKey); it != m_levels.end()) {
            it->second.manualDifficulty = difficulty;
            it->second.difficultyRank = rank;
            it->second.isDemon = isDemon;
            evaluateBadgesLocked();
            saveLocked(false);
        }
    }

    void LifeTracker::toggleShowcaseBadge(std::string const& badgeId) {
        std::lock_guard lock(m_mutex);
        auto it = std::find(m_showcaseBadges.begin(), m_showcaseBadges.end(), badgeId);
        if (it != m_showcaseBadges.end()) {
            m_showcaseBadges.erase(it);
        } else {
            if (m_showcaseBadges.size() >= 6) {
                m_showcaseBadges.erase(m_showcaseBadges.begin());
            }
            m_showcaseBadges.push_back(badgeId);
        }
        saveLocked(false);
    }

    void LifeTracker::saveNow(bool forceBackup) {
        std::lock_guard lock(m_mutex);
        if (m_dailySyncAccum > 0.0) {
            if (m_cachedDate.empty()) m_cachedDate = currentDateString();
            auto& day = m_daily[m_cachedDate];
            if (day.date.empty()) day.date = m_cachedDate;
            day.playtimeSec += m_dailySyncAccum;
            m_dailySyncAccum = 0.0;
        }
        consumePendingActionsLocked();
        evaluateBadgesLocked();
        saveLocked(forceBackup);
    }

    bool LifeTracker::exportToFile(std::filesystem::path const& path) const {
        std::lock_guard lock(m_mutex);
        std::error_code ec;
        saveLocked(false);
        return std::filesystem::copy_file(m_dataPath, path, std::filesystem::copy_options::overwrite_existing, ec);
    }

    bool LifeTracker::importFromFile(std::filesystem::path const& path) {
        std::lock_guard lock(m_mutex);
        std::ifstream in(path, std::ios::binary);
        if (!in.is_open()) return false;
        std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        auto parsed = matjson::parse(content);
        if (parsed.isErr()) return false;
        saveLocked(true); // backup current data first
        writeJsonAtomic(m_dataPath, parsed.unwrap());
        m_levels.clear();
        m_daily.clear();
        m_sessions.clear();
        m_badges.clear();
        m_showcaseBadges.clear();
        loadLocked();
        evaluateBadgesLocked();
        saveLocked(false);
        return true;
    }

    void LifeTracker::updateStreakLocked(std::string const& today) {
        if (m_lastActiveDate == today) return;
        if (m_lastActiveDate.empty()) {
            m_currentStreakDays = 1;
        } else {
            auto dPrev = parseDateDays(m_lastActiveDate);
            auto dToday = parseDateDays(today);
            if (dPrev >= 0 && dToday == dPrev + 1) {
                m_currentStreakDays += 1;
            } else if (dPrev >= 0 && dToday > dPrev + 1) {
                m_currentStreakDays = 1;
            } else if (m_currentStreakDays <= 0) {
                m_currentStreakDays = 1;
            }
        }
        m_lastActiveDate = today;
        if (m_currentStreakDays > m_longestStreakDays) {
            m_longestStreakDays = m_currentStreakDays;
        }
    }

    void LifeTracker::evaluateBadgesLocked() {
        int64_t now = nowUnix();
        auto unlock = [&](std::string const& id, bool cond) {
            auto& b = m_badges[id];
            b.id = id;
            if (cond && !b.unlocked) {
                b.unlocked = true;
                b.unlockedAt = now;
            }
        };

        double hours = m_totalPlaytimeSec / 3600.0;
        int completedCount = 0;
        int demonCompleted = 0;
        int extremeCompleted = 0;
        double maxLevelHours = 0.0;
        double totalPracticeSec = 0.0;
        int64_t maxLevelAttempts = 0;
        int64_t maxLevelDeaths = 0;

        for (auto const& [k, lvl] : m_levels) {
            if (lvl.completed) {
                completedCount++;
                if (lvl.isDemon) demonCompleted++;
                if (lvl.difficultyRank >= 11) extremeCompleted++; // Extreme Demon = 11
            }
            totalPracticeSec += lvl.practicePlaytimeSec;
            maxLevelHours = std::max(maxLevelHours, lvl.totalPlaytimeSec / 3600.0);
            maxLevelAttempts = std::max(maxLevelAttempts, lvl.attempts);
            maxLevelDeaths = std::max(maxLevelDeaths, lvl.deaths);
        }

        // TIME BADGES
        unlock("time_first_hour", hours >= 1.0);
        unlock("time_dedicated_10h", hours >= 10.0);
        unlock("time_100h", hours >= 100.0);
        unlock("time_500h", hours >= 500.0);
        unlock("time_1000h", hours >= 1000.0);
        unlock("time_veteran_2500h", hours >= 2500.0);

        // DEATH BADGES
        unlock("death_first_blood", m_totalDeaths >= 1);
        unlock("death_collector_500", m_totalDeaths >= 500);
        unlock("death_thousands_5k", m_totalDeaths >= 5000);
        unlock("death_hundred_k", m_totalDeaths >= 100000);

        // PROGRESSION BADGES
        unlock("prog_first_complete", completedCount >= 1);
        unlock("prog_demon_slayer", demonCompleted >= 1);
        unlock("prog_demon_hunter_10", demonCompleted >= 10);
        unlock("prog_extreme_conqueror", extremeCompleted >= 1);
        unlock("prog_pb_breaker", completedCount >= 5);

        // DEDICATION BADGES
        unlock("ded_marathon_2h", m_longestSessionSec >= 7200.0);
        unlock("ded_night_owl", m_nightOwlMinutes >= 120);
        unlock("ded_daily_grinder_7d", m_longestStreakDays >= 7);
        unlock("ded_consistency_king_30d", m_longestStreakDays >= 30);

        // LEVEL-SPECIFIC BADGES
        unlock("lvl_dedicated_10h", maxLevelHours >= 10.0);
        unlock("lvl_attempt_collector_5k", maxLevelAttempts >= 5000);
        unlock("lvl_breakthrough_100k_att", m_totalAttempts >= 100000);
        unlock("lvl_unbreakable_2k_deaths", maxLevelDeaths >= 2000);
        unlock("lvl_explorer_50", static_cast<int>(m_levels.size()) >= 50);

        // SECRET / SPECIAL VAULT ACHIEVEMENTS
        unlock("secret_flawless_clear", m_secretFlawlessClear);
        unlock("secret_one_tap", m_secretOneTap);
        unlock("secret_practice_architect", (totalPracticeSec / 60.0) >= 100.0);
        unlock("secret_marathon_500", m_secretMarathon500);
    }

    void LifeTracker::loadLocked() {
        auto tryLoadFile = [&](std::filesystem::path const& path) -> bool {
            std::ifstream in(path, std::ios::binary);
            if (!in.is_open()) return false;
            std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            auto res = matjson::parse(content);
            if (res.isErr()) return false;
            auto root = res.unwrap();
            if (!root.isObject()) return false;

            m_totalPlaytimeSec = root["totalPlaytimeSec"].asDouble().unwrapOr(0.0);
            m_longestSessionSec = root["longestSessionSec"].asDouble().unwrapOr(0.0);
            m_totalAttempts = root["totalAttempts"].asInt().unwrapOr(0);
            m_totalDeaths = root["totalDeaths"].asInt().unwrapOr(0);
            m_nightOwlMinutes = root["nightOwlMinutes"].asInt().unwrapOr(0);
            m_longestStreakDays = root["longestStreakDays"].asInt().unwrapOr(0);
            m_currentStreakDays = root["currentStreakDays"].asInt().unwrapOr(0);
            m_lastActiveDate = root["lastActiveDate"].asString().unwrapOrDefault();
            m_secretFlawlessClear = root["secretFlawlessClear"].asBool().unwrapOr(false);
            m_secretOneTap = root["secretOneTap"].asBool().unwrapOr(false);
            m_secretMarathon500 = root["secretMarathon500"].asBool().unwrapOr(false);

            if (auto lvls = root["levels"].asArray(); lvls.isOk()) {
                for (auto const& item : lvls.unwrap()) {
                    LevelStats ls;
                    ls.key = item["key"].asString().unwrapOrDefault();
                    if (ls.key.empty()) continue;
                    ls.levelId = item["levelId"].asInt().unwrapOr(0);
                    ls.name = item["name"].asString().unwrapOrDefault();
                    ls.creator = item["creator"].asString().unwrapOrDefault();
                    ls.difficulty = item["difficulty"].asString().unwrapOr("N/A");
                    ls.manualDifficulty = item["manualDifficulty"].asString().unwrapOrDefault();
                    ls.difficultyRank = static_cast<int>(item["difficultyRank"].asInt().unwrapOr(0));
                    ls.isDemon = item["isDemon"].asBool().unwrapOr(false);
                    ls.isPlatformer = item["isPlatformer"].asBool().unwrapOr(false);
                    ls.firstPlayed = item["firstPlayed"].asInt().unwrapOr(0);
                    ls.lastPlayed = item["lastPlayed"].asInt().unwrapOr(0);
                    ls.totalPlaytimeSec = item["totalPlaytimeSec"].asDouble().unwrapOr(0.0);
                    ls.normalPlaytimeSec = item["normalPlaytimeSec"].asDouble().unwrapOr(0.0);
                    ls.practicePlaytimeSec = item["practicePlaytimeSec"].asDouble().unwrapOr(0.0);
                    ls.attempts = item["attempts"].asInt().unwrapOr(0);
                    ls.normalAttempts = item["normalAttempts"].asInt().unwrapOr(0);
                    ls.practiceAttempts = item["practiceAttempts"].asInt().unwrapOr(0);
                    ls.deaths = item["deaths"].asInt().unwrapOr(0);
                    ls.sessions = item["sessions"].asInt().unwrapOr(0);
                    ls.successfulRuns = item["successfulRuns"].asInt().unwrapOr(0);
                    ls.failedRuns = item["failedRuns"].asInt().unwrapOr(0);
                    ls.bestNormalPct = item["bestNormalPct"].asDouble().unwrapOr(0.0);
                    ls.bestPracticePct = item["bestPracticePct"].asDouble().unwrapOr(0.0);
                    ls.completed = item["completed"].asBool().unwrapOr(false);
                    m_levels[ls.key] = std::move(ls);
                }
            }

            if (auto days = root["daily"].asArray(); days.isOk()) {
                for (auto const& d : days.unwrap()) {
                    DailyActivity da;
                    da.date = d["date"].asString().unwrapOrDefault();
                    if (da.date.empty()) continue;
                    da.playtimeSec = d["playtimeSec"].asDouble().unwrapOr(0.0);
                    da.attempts = d["attempts"].asInt().unwrapOr(0);
                    da.deaths = d["deaths"].asInt().unwrapOr(0);
                    m_daily[da.date] = std::move(da);
                }
            }

            if (auto sess = root["sessions"].asArray(); sess.isOk()) {
                for (auto const& s : sess.unwrap()) {
                    SessionRecord sr;
                    sr.id = s["id"].asString().unwrapOrDefault();
                    sr.levelKey = s["levelKey"].asString().unwrapOrDefault();
                    sr.levelName = s["levelName"].asString().unwrapOrDefault();
                    sr.startTime = s["startTime"].asInt().unwrapOr(0);
                    sr.endTime = s["endTime"].asInt().unwrapOr(0);
                    sr.durationSec = s["durationSec"].asDouble().unwrapOr(0.0);
                    sr.attempts = s["attempts"].asInt().unwrapOr(0);
                    sr.deaths = s["deaths"].asInt().unwrapOr(0);
                    sr.bestPct = s["bestPct"].asDouble().unwrapOr(0.0);
                    sr.completed = s["completed"].asBool().unwrapOr(false);
                    if (!sr.levelKey.empty()) m_sessions.push_back(std::move(sr));
                }
            }

            // Crash/unexpected shutdown recovery for any unclosed active session checkpoint
            if (root.contains("activeSession") && root["activeSession"].isObject()) {
                auto as = root["activeSession"];
                SessionRecord sr;
                sr.id = as["id"].asString().unwrapOrDefault();
                sr.levelKey = as["levelKey"].asString().unwrapOrDefault();
                sr.levelName = as["levelName"].asString().unwrapOrDefault();
                sr.startTime = as["startTime"].asInt().unwrapOr(0);
                sr.endTime = as["endTime"].asInt().unwrapOr(0);
                sr.durationSec = as["durationSec"].asDouble().unwrapOr(0.0);
                sr.attempts = as["attempts"].asInt().unwrapOr(0);
                sr.deaths = as["deaths"].asInt().unwrapOr(0);
                sr.bestPct = as["bestPct"].asDouble().unwrapOr(0.0);
                sr.completed = as["completed"].asBool().unwrapOr(false);
                if (!sr.levelKey.empty() && sr.durationSec >= 1.0) {
                    bool dup = false;
                    for (auto const& existing : m_sessions) {
                        if (existing.id == sr.id) { dup = true; break; }
                    }
                    if (!dup) m_sessions.push_back(std::move(sr));
                }
            }

            if (auto bdg = root["badges"].asArray(); bdg.isOk()) {
                for (auto const& b : bdg.unwrap()) {
                    BadgeProgress bp;
                    bp.id = b["id"].asString().unwrapOrDefault();
                    bp.unlocked = b["unlocked"].asBool().unwrapOr(false);
                    bp.unlockedAt = b["unlockedAt"].asInt().unwrapOr(0);
                    if (!bp.id.empty()) m_badges[bp.id] = std::move(bp);
                }
            }

            if (auto sc = root["showcaseBadges"].asArray(); sc.isOk()) {
                for (auto const& s : sc.unwrap()) {
                    if (auto id = s.asString(); id.isOk() && !id.unwrap().empty()) {
                        m_showcaseBadges.push_back(id.unwrap());
                    }
                }
            }
            return true;
        };

        if (!tryLoadFile(m_dataPath)) {
            tryLoadFile(m_backupPath);
        }
    }

    void LifeTracker::saveLocked(bool backup, bool async) const {
        if (m_dataPath.empty()) return;

        matjson::Value root = matjson::Value::object();
        root["schema"] = kSchemaVersion;
        root["totalPlaytimeSec"] = m_totalPlaytimeSec;
        root["longestSessionSec"] = m_longestSessionSec;
        root["totalAttempts"] = m_totalAttempts;
        root["totalDeaths"] = m_totalDeaths;
        root["nightOwlMinutes"] = m_nightOwlMinutes;
        root["longestStreakDays"] = m_longestStreakDays;
        root["currentStreakDays"] = m_currentStreakDays;
        root["lastActiveDate"] = m_lastActiveDate;
        root["secretFlawlessClear"] = m_secretFlawlessClear;
        root["secretOneTap"] = m_secretOneTap;
        root["secretMarathon500"] = m_secretMarathon500;

        std::vector<matjson::Value> lvls;
        lvls.reserve(m_levels.size());
        for (auto const& [k, l] : m_levels) {
            matjson::Value o = matjson::Value::object();
            o["key"] = l.key;
            o["levelId"] = l.levelId;
            o["name"] = l.name;
            o["creator"] = l.creator;
            o["difficulty"] = l.difficulty;
            o["manualDifficulty"] = l.manualDifficulty;
            o["difficultyRank"] = l.difficultyRank;
            o["isDemon"] = l.isDemon;
            o["isPlatformer"] = l.isPlatformer;
            o["firstPlayed"] = l.firstPlayed;
            o["lastPlayed"] = l.lastPlayed;
            o["totalPlaytimeSec"] = l.totalPlaytimeSec;
            o["normalPlaytimeSec"] = l.normalPlaytimeSec;
            o["practicePlaytimeSec"] = l.practicePlaytimeSec;
            o["attempts"] = l.attempts;
            o["normalAttempts"] = l.normalAttempts;
            o["practiceAttempts"] = l.practiceAttempts;
            o["deaths"] = l.deaths;
            o["sessions"] = l.sessions;
            o["successfulRuns"] = l.successfulRuns;
            o["failedRuns"] = l.failedRuns;
            o["bestNormalPct"] = l.bestNormalPct;
            o["bestPracticePct"] = l.bestPracticePct;
            o["completed"] = l.completed;
            lvls.push_back(std::move(o));
        }
        root["levels"] = lvls;

        std::vector<matjson::Value> days;
        days.reserve(m_daily.size());
        for (auto const& [k, d] : m_daily) {
            matjson::Value o = matjson::Value::object();
            o["date"] = d.date;
            o["playtimeSec"] = d.playtimeSec;
            o["attempts"] = d.attempts;
            o["deaths"] = d.deaths;
            days.push_back(std::move(o));
        }
        root["daily"] = days;

        std::vector<matjson::Value> sess;
        sess.reserve(m_sessions.size());
        for (auto const& s : m_sessions) {
            matjson::Value o = matjson::Value::object();
            o["id"] = s.id;
            o["levelKey"] = s.levelKey;
            o["levelName"] = s.levelName;
            o["startTime"] = s.startTime;
            o["endTime"] = s.endTime;
            o["durationSec"] = s.durationSec;
            o["attempts"] = s.attempts;
            o["deaths"] = s.deaths;
            o["bestPct"] = s.bestPct;
            o["completed"] = s.completed;
            sess.push_back(std::move(o));
        }
        root["sessions"] = sess;

        if (m_inLevel) {
            matjson::Value act = matjson::Value::object();
            act["id"] = m_activeSession.id;
            act["levelKey"] = m_activeSession.levelKey;
            act["levelName"] = m_activeSession.levelName;
            act["startTime"] = m_activeSession.startTime;
            act["endTime"] = m_activeSession.endTime;
            act["durationSec"] = m_activeSession.durationSec;
            act["attempts"] = m_activeSession.attempts;
            act["deaths"] = m_activeSession.deaths;
            act["bestPct"] = m_activeSession.bestPct;
            act["completed"] = m_activeSession.completed;
            root["activeSession"] = act;
        }

        std::vector<matjson::Value> bdg;
        bdg.reserve(m_badges.size());
        for (auto const& [k, b] : m_badges) {
            matjson::Value o = matjson::Value::object();
            o["id"] = b.id;
            o["unlocked"] = b.unlocked;
            o["unlockedAt"] = b.unlockedAt;
            bdg.push_back(std::move(o));
        }
        root["badges"] = bdg;

        std::vector<matjson::Value> sc;
        for (auto const& id : m_showcaseBadges) sc.push_back(id);
        root["showcaseBadges"] = sc;

        if (async) {
            auto path = m_dataPath;
            auto* flag = const_cast<std::atomic<bool>*>(&m_asyncSaveInFlight);
            std::thread([path = std::move(path), root = std::move(root), flag]() {
                writeJsonAtomic(path, root);
                flag->store(false);
            }).detach();
            return;
        }

        writeJsonAtomic(m_dataPath, root);
        if (backup) {
            std::error_code ec;
            std::filesystem::copy_file(m_dataPath, m_backupPath, std::filesystem::copy_options::overwrite_existing, ec);
        }
    }
}
