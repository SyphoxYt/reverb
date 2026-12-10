#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace reverb::life {
    struct LevelStats {
        std::string key;
        int64_t levelId = 0;
        std::string name;
        std::string creator;
        std::string difficulty = "N/A";
        std::string manualDifficulty;
        int difficultyRank = 0; // ordered scale for auto difficulty comparisons
        bool isDemon = false;
        bool isPlatformer = false;

        int64_t firstPlayed = 0;
        int64_t lastPlayed = 0;
        double totalPlaytimeSec = 0.0;
        double normalPlaytimeSec = 0.0;
        double practicePlaytimeSec = 0.0;

        int64_t attempts = 0;
        int64_t normalAttempts = 0;
        int64_t practiceAttempts = 0;
        int64_t deaths = 0;
        int64_t sessions = 0;
        int64_t successfulRuns = 0;
        int64_t failedRuns = 0;

        double bestNormalPct = 0.0;
        double bestPracticePct = 0.0;
        bool completed = false;
    };

    struct SessionRecord {
        std::string id;
        std::string levelKey;
        std::string levelName;
        int64_t startTime = 0;
        int64_t endTime = 0;
        double durationSec = 0.0;
        int64_t attempts = 0;
        int64_t deaths = 0;
        double bestPct = 0.0;
        bool completed = false;
    };

    struct DailyActivity {
        std::string date; // YYYY-MM-DD
        double playtimeSec = 0.0;
        int64_t attempts = 0;
        int64_t deaths = 0;
    };

    struct BadgeProgress {
        std::string id;
        bool unlocked = false;
        int64_t unlockedAt = 0;
    };

    class LifeTracker {
    public:
        static LifeTracker& get();

        void init(std::filesystem::path const& saveDir);
        void shutdown();

        // Gameplay lifecycle events (called from PlayLayer hooks)
        void onLevelEnter(
            int64_t levelId,
            std::string const& name,
            std::string const& creator,
            std::string const& difficulty,
            int difficultyRank,
            bool isDemon,
            bool isPlatformer
        );
        void onLevelExit();
        void onAttemptStart(bool isPractice);
        void onPlayerDeath(double percent, bool isPractice);
        void onLevelComplete(bool isPractice);
        void onActiveGameplayTick(double dt, double currentPercent, bool isPractice);

        // User actions (from QML IPC or mod)
        void setManualDifficulty(std::string const& levelKey, std::string const& difficulty, int rank, bool isDemon);
        void toggleShowcaseBadge(std::string const& badgeId);
        void saveNow(bool forceBackup = false);
        bool importFromFile(std::filesystem::path const& path);
        bool exportToFile(std::filesystem::path const& path) const;

        [[nodiscard]] std::filesystem::path getDataPath() const { return m_dataPath; }
        [[nodiscard]] double getActiveSessionDuration() const;

    private:
        LifeTracker() = default;
        void loadLocked();
        void saveLocked(bool backup, bool async = false) const;
        void evaluateBadgesLocked();
        void updateStreakLocked(std::string const& today);

        static std::string currentDateString();
        static int currentHour();
        static std::string makeLevelKey(int64_t id, std::string const& name, std::string const& creator);

        mutable std::mutex m_mutex;
        std::filesystem::path m_saveDir;
        std::filesystem::path m_dataPath;
        std::filesystem::path m_backupPath;
        std::filesystem::path m_actionsPath;
        void consumePendingActionsLocked();
        // Folds pending playtime into today's bucket and writes the save in
        // the background. Caller must hold m_mutex.
        void flushPeriodicSaveLocked();

        std::unordered_map<std::string, LevelStats> m_levels;
        std::unordered_map<std::string, DailyActivity> m_daily;
        std::vector<SessionRecord> m_sessions;
        std::unordered_map<std::string, BadgeProgress> m_badges;
        std::vector<std::string> m_showcaseBadges;

        // Global totals & records
        double m_totalPlaytimeSec = 0.0;
        double m_longestSessionSec = 0.0;
        int64_t m_totalAttempts = 0;
        int64_t m_totalDeaths = 0;
        int64_t m_nightOwlMinutes = 0; // playtime between 00:00 and 05:00
        int64_t m_longestStreakDays = 0;
        int64_t m_currentStreakDays = 0;
        std::string m_lastActiveDate;

        // Active session tracking
        bool m_inLevel = false;
        std::string m_activeLevelKey;
        SessionRecord m_activeSession;
        bool m_attemptHasDied = false;
        bool m_attemptHasStarted = false;
        double m_dirtySaveAccum = 0.0;
        double m_dailySyncAccum = 0.0;
        double m_timeCacheAccum = 999.0;
        std::string m_cachedDate;
        int m_cachedHour = 0;
        std::atomic<bool> m_asyncSaveInFlight{false};

        // Secret badge milestone flags
        bool m_secretFlawlessClear = false;
        bool m_secretOneTap = false;
        bool m_secretMarathon500 = false;
    };
}
