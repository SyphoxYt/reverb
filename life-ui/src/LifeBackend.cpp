#include "LifeBackend.hpp"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <mutex>

namespace lifeui {
    namespace {
    }

    LifeBackend::LifeBackend(QString const& dataFilePath, QObject* parent)
        : QObject(parent)
        , m_dataPath(dataFilePath)
    {
        QFileInfo fi(m_dataPath);
        m_actionsPath = fi.absolutePath() + "/reverb_life_actions.jsonl";
        m_backupsDir = fi.absolutePath() + "/life_backups";
        QDir().mkpath(m_backupsDir);

        QSettings settings("Reverb", "ReverbLife");
        if (!settings.value("migratedDefaultSolarisV111", false).toBool()) {
            settings.setValue("themeName", QStringLiteral("Solaris"));
            settings.setValue("migratedDefaultSolarisV111", true);
        }
        m_themeName = settings.value("themeName", "Solaris").toString();
        m_customAccent = settings.value("customAccent", "").toString();
        m_bgIntensity = std::clamp(settings.value("bgIntensity", 0.85).toDouble(), 0.20, 1.00);
        m_glassOpacity = std::clamp(settings.value("glassOpacity", 0.78).toDouble(), 0.35, 0.96);
        // Full-screen blur is optional and can be costly on weaker GPUs. Keep
        // it off for fresh installs; an existing saved value remains respected.
        m_blurIntensity = std::clamp(settings.value("blurIntensity", 0.00).toDouble(), 0.00, 1.50);
        m_animationIntensity = std::clamp(settings.value("animationIntensity", 1.00).toDouble(), 0.00, 1.50);
        m_cornerRadius = std::clamp(settings.value("cornerRadius", 18).toInt(), 8, 28);
        m_reducedMotion = settings.value("reducedMotion", false).toBool();

        m_levelsFilter.setSourceModel(&m_levelsModel);

        if (QFile::exists(m_dataPath)) {
            m_watcher.addPath(m_dataPath);
        } else {
            m_watcher.addPath(fi.absolutePath());
        }

        // Qt shares Geometry Dash's Win32 message loop, so anything that fires
        // here while the dashboard is closed runs in the middle of gameplay.
        // The tracker rewrites the data file while you play; parsing it on
        // every write caused the stutters after Life had been opened once.
        // While hidden we only remember that the file changed.
        auto onDataFileTouched = [this](QString const&) {
            if (QFile::exists(m_dataPath) && !m_watcher.files().contains(m_dataPath)) {
                m_watcher.addPath(m_dataPath);
            }
            if (!m_panelVisible) {
                m_reloadPending = true;
                return;
            }
            reloadData();
        };
        connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, onDataFileTouched);
        connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, onDataFileTouched);

        // The poll is only a fallback for missed watcher events, so it runs
        // while the panel is on screen and is stopped as soon as it closes.
        m_pollTimer.setInterval(2500);
        connect(&m_pollTimer, &QTimer::timeout, this, &LifeBackend::reloadData);

        reloadData();
    }

    void LifeBackend::setViewportSize(int w, int h) {
        if (w <= 0 || h <= 0) return;
        if (m_viewportWidth == w && m_viewportHeight == h) return;
        m_viewportWidth = w;
        m_viewportHeight = h;
        emit viewportChanged();
    }

    void LifeBackend::setPanelVisibleState(bool vis) {
        if (m_panelVisible == vis) return;
        m_panelVisible = vis;
        if (vis) {
            if (m_reloadPending) {
                m_reloadPending = false;
                reloadData();
            }
            m_pollTimer.start();
        } else {
            m_pollTimer.stop();
        }
        emit panelVisibilityChanged();
    }

    QVariantMap LifeBackend::loadPanelGeometry() const {
        QSettings settings("Reverb", "ReverbLife");
        const bool valid = settings.contains("panelGeometry/width") && settings.contains("panelGeometry/height");
        return {
            {"valid", valid},
            {"x", settings.value("panelGeometry/x", 50).toDouble()},
            {"y", settings.value("panelGeometry/y", 30).toDouble()},
            {"width", settings.value("panelGeometry/width", 1060).toDouble()},
            {"height", settings.value("panelGeometry/height", 660).toDouble()},
            {"maximized", settings.value("panelGeometry/maximized", false).toBool()}
        };
    }

    void LifeBackend::savePanelGeometry(double x, double y, double width, double height, bool maximized) {
        // Ignore nonsense values (NaN or a zero-sized panel) so one bad frame
        // during a resize can't overwrite a good saved layout.
        if (!std::isfinite(x) || !std::isfinite(y) || !(width > 1.0) || !(height > 1.0)) return;
        QSettings settings("Reverb", "ReverbLife");
        settings.setValue("panelGeometry/x", x);
        settings.setValue("panelGeometry/y", y);
        settings.setValue("panelGeometry/width", width);
        settings.setValue("panelGeometry/height", height);
        settings.setValue("panelGeometry/maximized", maximized);
    }

    void LifeBackend::setThemeName(QString const& val) {
        if (m_themeName == val) return;
        m_themeName = val;
        QSettings("Reverb", "ReverbLife").setValue("themeName", val);
        emit settingsChanged();
        emit statusToast("Theme Applied", val);
    }

    void LifeBackend::setCustomAccent(QString const& val) {
        if (m_customAccent == val) return;
        m_customAccent = val;
        QSettings("Reverb", "ReverbLife").setValue("customAccent", val);
        emit settingsChanged();
    }

    void LifeBackend::setBgIntensity(double val) {
        val = std::clamp(val, 0.20, 1.00);
        if (std::abs(m_bgIntensity - val) < 0.005) return;
        m_bgIntensity = val;
        QSettings("Reverb", "ReverbLife").setValue("bgIntensity", val);
        emit settingsChanged();
    }

    void LifeBackend::setGlassOpacity(double val) {
        val = std::clamp(val, 0.35, 0.96);
        if (std::abs(m_glassOpacity - val) < 0.005) return;
        m_glassOpacity = val;
        QSettings("Reverb", "ReverbLife").setValue("glassOpacity", val);
        emit settingsChanged();
    }

    void LifeBackend::setBlurIntensity(double val) {
        val = std::clamp(val, 0.00, 1.50);
        if (std::abs(m_blurIntensity - val) < 0.005) return;
        m_blurIntensity = val;
        QSettings("Reverb", "ReverbLife").setValue("blurIntensity", val);
        emit settingsChanged();
    }

    void LifeBackend::setAnimationIntensity(double val) {
        val = std::clamp(val, 0.00, 1.50);
        if (std::abs(m_animationIntensity - val) < 0.005) return;
        m_animationIntensity = val;
        QSettings("Reverb", "ReverbLife").setValue("animationIntensity", val);
        emit settingsChanged();
    }

    void LifeBackend::setCornerRadius(int val) {
        val = std::clamp(val, 8, 28);
        if (m_cornerRadius == val) return;
        m_cornerRadius = val;
        QSettings("Reverb", "ReverbLife").setValue("cornerRadius", val);
        emit settingsChanged();
    }

    void LifeBackend::setReducedMotion(bool val) {
        if (m_reducedMotion == val) return;
        m_reducedMotion = val;
        QSettings("Reverb", "ReverbLife").setValue("reducedMotion", val);
        emit settingsChanged();
    }

    void LifeBackend::notifyPanelHidden() {
        setPanelVisibleState(false);
    }

    QString LifeBackend::formatDuration(double seconds) const {
        if (seconds < 60.0) return QString("%1s").arg(static_cast<int>(std::round(seconds)));
        qint64 totalMin = static_cast<qint64>(seconds / 60.0);
        if (totalMin < 60) return QString("%1m").arg(totalMin);
        qint64 hrs = totalMin / 60;
        qint64 mins = totalMin % 60;
        return mins > 0 ? QString("%1h %2m").arg(hrs).arg(mins) : QString("%1h").arg(hrs);
    }

    QString LifeBackend::formatDate(qint64 unixSec) const {
        if (unixSec <= 0) return "—";
        return QDateTime::fromSecsSinceEpoch(unixSec).toString("MMM d, yyyy · hh:mm");
    }

    void LifeBackend::reloadData() {
        loadJson();
    }

    void LifeBackend::appendAction(QVariantMap const& action) {
        QFile f(m_actionsPath);
        if (f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            auto doc = QJsonDocument::fromVariant(action);
            f.write(doc.toJson(QJsonDocument::Compact));
            f.write("\n");
            f.close();
        }
    }

    void LifeBackend::setLevelManualDifficulty(QString const& levelKey, QString const& diffName, int rank, bool isDemon) {
        for (auto& lvl : m_allLevels) {
            if (lvl.key == levelKey) {
                lvl.manualDifficulty = diffName;
                lvl.difficultyRank = rank;
                lvl.isDemon = isDemon;
                break;
            }
        }
        appendAction({
            {"type", "setDifficulty"},
            {"levelKey", levelKey},
            {"difficulty", diffName},
            {"rank", rank},
            {"isDemon", isDemon}
        });
        m_levelsModel.setEntries(m_allLevels);
        rebuildDerivedStats(m_allLevels, m_allSessions);
        emit statusToast("Difficulty Updated", diffName);
        emit dataUpdated();
    }

    void LifeBackend::toggleShowcaseBadge(QString const& badgeId) {
        if (m_showcaseIds.contains(badgeId)) {
            m_showcaseIds.removeAll(badgeId);
        } else {
            if (m_showcaseIds.size() >= 6) m_showcaseIds.removeFirst();
            m_showcaseIds.push_back(badgeId);
        }
        appendAction({
            {"type", "toggleShowcase"},
            {"badgeId", badgeId}
        });
        rebuildDerivedStats(m_allLevels, m_allSessions);
        emit dataUpdated();
    }

    bool LifeBackend::createBackupSnapshot() {
        if (!QFile::exists(m_dataPath)) {
            emit statusToast("Backup Skipped", "No saved career file yet");
            return false;
        }
        QDir().mkpath(m_backupsDir);
        QString name = QString("life_backup_%1.json").arg(QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss_zzz"));
        QString dst = m_backupsDir + "/" + name;
        bool ok = QFile::copy(m_dataPath, dst);
        emit statusToast(ok ? "Snapshot Saved" : "Snapshot Failed", ok ? name : "Could not copy database");
        return ok;
    }

    QVariantList LifeBackend::getBackupsList() const {
        QVariantList out;
        QDir dir(m_backupsDir);
        auto entries = dir.entryInfoList({"*.json"}, QDir::Files, QDir::Time);
        for (auto const& fi : entries) {
            double kb = fi.size() / 1024.0;
            out.push_back(QVariantMap{
                {"fileName", fi.fileName()},
                {"sizeText", QString("%1 KB").arg(kb, 0, 'f', 1)},
                {"dateText", fi.lastModified().toString("MMM d, yyyy · hh:mm")}
            });
        }
        return out;
    }

    bool LifeBackend::restoreBackupSnapshot(QString const& fileName) {
        QString src = m_backupsDir + "/" + fileName;
        if (!QFile::exists(src)) return false;
        return importData(src);
    }

    bool LifeBackend::exportData(QString const& fileUrl) {
        QString path = fileUrl.startsWith("file:") ? QUrl(fileUrl).toLocalFile() : fileUrl;
        if (path.isEmpty() || !QFile::exists(m_dataPath)) return false;
        QFile source(m_dataPath);
        QSaveFile target(path);
        bool ok = source.open(QIODevice::ReadOnly) && target.open(QIODevice::WriteOnly);
        if (ok) {
            auto bytes = source.readAll();
            ok = !source.error() && target.write(bytes) == bytes.size() && target.commit();
        }
        if (!ok) target.cancelWriting();
        emit statusToast(ok ? "Export Complete" : "Export Failed", ok ? path : "Could not write file");
        return ok;
    }

    bool LifeBackend::importData(QString const& fileUrl) {
        QString path = fileUrl.startsWith("file:") ? QUrl(fileUrl).toLocalFile() : fileUrl;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return false;
        auto bytes = f.readAll();
        auto doc = QJsonDocument::fromJson(bytes);
        if (f.error() || !doc.isObject()) {
            emit statusToast("Import Failed", "Invalid Reverb Life JSON file");
            return false;
        }
        QSaveFile out(m_dataPath);
        auto output = doc.toJson(QJsonDocument::Indented);
        if (!out.open(QIODevice::WriteOnly) || out.write(output) != output.size() || !out.commit()) {
            out.cancelWriting();
            emit statusToast("Import Failed", "Could not write career data");
            return false;
        }
        appendAction({{"type", "import"}, {"path", path}});
        reloadData();
        emit statusToast("Vault & Career Restored", "Backup imported successfully");
        return true;
    }

    void LifeBackend::loadJson() {
        QFile file(m_dataPath);
        if (!file.open(QIODevice::ReadOnly)) {
            QString backupPath = m_dataPath;
            backupPath.replace("reverb_life.json", "reverb_life.backup.json");
            file.setFileName(backupPath);
            if (!file.open(QIODevice::ReadOnly)) {
                rebuildDerivedStats({}, {});
                m_initialLoadDone = true;
                emit dataUpdated();
                return;
            }
        }

        QJsonParseError err;
        auto doc = QJsonDocument::fromJson(file.readAll(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            return;
        }
        auto root = doc.object();

        m_totalPlaytimeSec = root["totalPlaytimeSec"].toDouble(0.0);
        m_longestSessionSec = root["longestSessionSec"].toDouble(0.0);
        m_totalAttempts = root["totalAttempts"].toInteger(0);
        m_totalDeaths = root["totalDeaths"].toInteger(0);
        m_nightOwlMinutes = root["nightOwlMinutes"].toInteger(0);
        m_longestStreak = root["longestStreakDays"].toInteger(0);
        m_currentStreak = root["currentStreakDays"].toInteger(0);
        m_secretFlawlessClear = root["secretFlawlessClear"].toBool(false);
        m_secretOneTap = root["secretOneTap"].toBool(false);
        m_secretMarathon500 = root["secretMarathon500"].toBool(false);

        m_daily.clear();
        for (auto const& val : root["daily"].toArray()) {
            auto o = val.toObject();
            auto date = o["date"].toString();
            if (date.isEmpty()) continue;
            DailyBucket b;
            b.playtimeSec = o["playtimeSec"].toDouble(0.0);
            b.attempts = o["attempts"].toInteger(0);
            b.deaths = o["deaths"].toInteger(0);
            m_daily[date] = b;
        }

        QVector<LevelEntry> levels;
        for (auto const& val : root["levels"].toArray()) {
            auto o = val.toObject();
            LevelEntry e;
            e.key = o["key"].toString();
            if (e.key.isEmpty()) continue;
            e.levelId = o["levelId"].toInteger(0);
            e.name = o["name"].toString("Unknown Level");
            e.creator = o["creator"].toString("Unknown");
            e.difficulty = o["difficulty"].toString("N/A");
            e.manualDifficulty = o["manualDifficulty"].toString();
            e.difficultyRank = o["difficultyRank"].toInt(0);
            e.isDemon = o["isDemon"].toBool(false);
            e.isPlatformer = o["isPlatformer"].toBool(false);
            e.firstPlayed = o["firstPlayed"].toInteger(0);
            e.lastPlayed = o["lastPlayed"].toInteger(0);
            e.totalPlaytimeSec = o["totalPlaytimeSec"].toDouble(0.0);
            e.normalPlaytimeSec = o["normalPlaytimeSec"].toDouble(0.0);
            e.practicePlaytimeSec = o["practicePlaytimeSec"].toDouble(0.0);
            e.attempts = o["attempts"].toInteger(0);
            e.normalAttempts = o["normalAttempts"].toInteger(0);
            e.practiceAttempts = o["practiceAttempts"].toInteger(0);
            e.deaths = o["deaths"].toInteger(0);
            e.sessions = o["sessions"].toInteger(0);
            e.successfulRuns = o["successfulRuns"].toInteger(0);
            e.failedRuns = o["failedRuns"].toInteger(0);
            e.bestNormalPct = o["bestNormalPct"].toDouble(0.0);
            e.bestPracticePct = o["bestPracticePct"].toDouble(0.0);
            e.completed = o["completed"].toBool(false);
            levels.push_back(std::move(e));
        }

        QVector<SessionItem> sessions;
        for (auto const& val : root["sessions"].toArray()) {
            auto o = val.toObject();
            SessionItem s;
            s.id = o["id"].toString();
            s.levelKey = o["levelKey"].toString();
            s.levelName = o["levelName"].toString();
            s.startTime = o["startTime"].toInteger(0);
            s.endTime = o["endTime"].toInteger(0);
            s.durationSec = o["durationSec"].toDouble(0.0);
            s.attempts = o["attempts"].toInteger(0);
            s.deaths = o["deaths"].toInteger(0);
            s.bestPct = o["bestPct"].toDouble(0.0);
            s.completed = o["completed"].toBool(false);
            sessions.push_back(std::move(s));
        }
        if (root.contains("activeSession") && root["activeSession"].isObject()) {
            auto o = root["activeSession"].toObject();
            SessionItem s;
            s.id = o["id"].toString();
            s.levelKey = o["levelKey"].toString();
            s.levelName = o["levelName"].toString() + " (Live)";
            s.startTime = o["startTime"].toInteger(0);
            s.endTime = o["endTime"].toInteger(0);
            s.durationSec = o["durationSec"].toDouble(0.0);
            s.attempts = o["attempts"].toInteger(0);
            s.deaths = o["deaths"].toInteger(0);
            s.bestPct = o["bestPct"].toDouble(0.0);
            s.completed = o["completed"].toBool(false);
            if (!s.levelKey.isEmpty() && s.durationSec >= 1.0) {
                bool dup = false;
                for (auto const& ex : sessions) {
                    if (ex.id == s.id) { dup = true; break; }
                }
                if (!dup) sessions.push_back(std::move(s));
            }
        }
        std::sort(sessions.begin(), sessions.end(), [](auto const& a, auto const& b) {
            return a.startTime > b.startTime;
        });

        QMap<QString, qint64> unlockedMap;
        for (auto const& val : root["badges"].toArray()) {
            auto o = val.toObject();
            if (o["unlocked"].toBool(false)) {
                unlockedMap[o["id"].toString()] = o["unlockedAt"].toInteger(0);
            }
        }

        m_showcaseIds.clear();
        for (auto const& val : root["showcaseBadges"].toArray()) {
            m_showcaseIds.push_back(val.toString());
        }

        m_allLevels = levels;
        m_allSessions = sessions;
        m_levelsModel.setEntries(levels);
        m_historyModel.setItems(sessions);

        m_allBadges.clear();
        for (auto it = unlockedMap.begin(); it != unlockedMap.end(); ++it) {
            BadgeItem tmp;
            tmp.id = it.key();
            tmp.unlockedAt = it.value();
            tmp.unlocked = true;
            m_allBadges.push_back(tmp);
        }

        rebuildDerivedStats(levels, sessions);
        m_initialLoadDone = true;
        m_lastSyncText = QDateTime::currentDateTime().toString("hh:mm:ss");
        emit dataUpdated();
    }

    void LifeBackend::rebuildDerivedStats(QVector<LevelEntry> const& levels, QVector<SessionItem> const& sessions) {
        m_uniqueLevels = static_cast<int>(levels.size());
        m_completedLevels = 0;

        double totalSessDur = 0.0;
        for (auto const& s : sessions) totalSessDur += s.durationSec;
        m_avgSessionSec = sessions.isEmpty() ? 0.0 : (totalSessDur / sessions.size());

        LevelEntry const* mostPlayed = nullptr;
        LevelEntry const* mostDeaths = nullptr;
        LevelEntry const* mostTime = nullptr;
        LevelEntry const* hardestAtt = nullptr;
        LevelEntry const* hardestComp = nullptr;
        LevelEntry const* hardestDemonAtt = nullptr;
        LevelEntry const* hardestDemonComp = nullptr;

        double maxLevelHours = 0.0;
        double totalPracticeSec = 0.0;
        qint64 maxLevelAtt = 0;
        qint64 maxLevelDeaths = 0;
        int demonCompleted = 0;
        int extremeCompleted = 0;

        for (auto const& l : levels) {
            if (l.completed) {
                m_completedLevels++;
                if (l.isDemon) demonCompleted++;
                if (l.difficultyRank >= 11) extremeCompleted++;
            }
            totalPracticeSec += l.practicePlaytimeSec;
            if (!mostPlayed || l.totalPlaytimeSec > mostPlayed->totalPlaytimeSec) mostPlayed = &l;
            if (!mostTime || l.totalPlaytimeSec > mostTime->totalPlaytimeSec) mostTime = &l;
            if (!mostDeaths || l.deaths > mostDeaths->deaths) mostDeaths = &l;

            if (!hardestAtt || l.difficultyRank > hardestAtt->difficultyRank) hardestAtt = &l;
            if (l.completed && (!hardestComp || l.difficultyRank > hardestComp->difficultyRank)) hardestComp = &l;

            if (l.isDemon && (!hardestDemonAtt || l.difficultyRank > hardestDemonAtt->difficultyRank)) hardestDemonAtt = &l;
            if (l.isDemon && l.completed && (!hardestDemonComp || l.difficultyRank > hardestDemonComp->difficultyRank)) hardestDemonComp = &l;

            maxLevelHours = std::max(maxLevelHours, l.totalPlaytimeSec / 3600.0);
            maxLevelAtt = std::max(maxLevelAtt, l.attempts);
            maxLevelDeaths = std::max(maxLevelDeaths, l.deaths);
        }

        m_mostPlayedLevel = mostPlayed ? mostPlayed->name : "None yet";
        m_mostPlayedHoursText = mostPlayed ? formatDuration(mostPlayed->totalPlaytimeSec) : "0m";
        m_mostTimeLevel = mostTime ? mostTime->name : "None yet";
        m_mostTimeText = mostTime ? formatDuration(mostTime->totalPlaytimeSec) : "0m";
        m_mostDeathsLevel = mostDeaths ? mostDeaths->name : "None yet";
        m_mostDeathsCount = mostDeaths ? mostDeaths->deaths : 0;

        m_hardestLevelAttempted = hardestAtt ? QString("%1 (%2)").arg(hardestAtt->name, hardestAtt->effectiveDifficulty()) : "None yet";
        m_hardestLevelCompleted = hardestComp ? QString("%1 (%2)").arg(hardestComp->name, hardestComp->effectiveDifficulty()) : "None yet";
        m_hardestDemonAttempted = hardestDemonAtt ? QString("%1 (%2)").arg(hardestDemonAtt->name, hardestDemonAtt->effectiveDifficulty()) : "None yet";
        m_hardestDemonCompleted = hardestDemonComp ? QString("%1 (%2)").arg(hardestDemonComp->name, hardestDemonComp->effectiveDifficulty()) : "None yet";

        QMap<QString, qint64> unlockDates;
        for (auto const& prev : m_allBadges) {
            if (prev.unlocked) unlockDates[prev.id] = prev.unlockedAt;
        }

        QVector<BadgeItem> badges;
        double hours = m_totalPlaytimeSec / 3600.0;
        auto addBadge = [&](QString id, QString name, QString cat, QString rarity, QString desc, QString cond, QString art, double curVal, double targetVal) {
            BadgeItem b;
            b.id = id;
            b.name = name;
            b.category = cat;
            b.rarity = rarity;
            b.description = desc;
            b.conditionText = cond;
            b.artType = art;
            b.progress = std::clamp(targetVal > 0.0 ? (curVal / targetVal) : 0.0, 0.0, 1.0);
            b.unlocked = (curVal >= targetVal) || unlockDates.contains(id);
            b.unlockedAt = unlockDates.value(id, b.unlocked ? QDateTime::currentSecsSinceEpoch() : 0);
            if (b.unlocked) b.progress = 1.0;
            b.progressText = QString("%1 / %2").arg(static_cast<qint64>(std::min(curVal, targetVal))).arg(static_cast<qint64>(targetVal));
            b.showcased = m_showcaseIds.contains(id);
            badges.push_back(b);

            if (b.unlocked) {
                if (m_initialLoadDone && !m_knownUnlockedIds.contains(b.id)) {
                    emit badgeUnlocked(QVariantMap{
                        {"badgeId", b.id},
                        {"name", b.name},
                        {"category", b.category},
                        {"rarity", b.rarity},
                        {"description", b.description},
                        {"artType", b.artType}
                    });
                }
                m_knownUnlockedIds.insert(b.id);
            }
        };

        // Preserve all 24 existing achievements + add 4 Secret Vault collectibles
        addBadge("time_first_hour", "First Hour", "Time", "Common", "Your Geometry Dash chronicle begins.", "Play 1 active hour", "hourglass", hours, 1);
        addBadge("time_dedicated_10h", "Dedicated Dasher", "Time", "Uncommon", "Building muscle memory block by block.", "Play 10 active hours", "hourglass", hours, 10);
        addBadge("time_100h", "Centurion", "Time", "Rare", "One hundred hours of pure precision.", "Play 100 active hours", "chrono_ring", hours, 100);
        addBadge("time_500h", "Half-Millennium", "Time", "Epic", "Countless clicks forged into instinct.", "Play 500 active hours", "chrono_ring", hours, 500);
        addBadge("time_1000h", "Grandmaster of Time", "Time", "Legendary", "One thousand hours inside the geometry realm.", "Play 1,000 active hours", "celestial_core", hours, 1000);
        addBadge("time_veteran_2500h", "Timeless Sovereign", "Time", "Mythic", "Among the rarest veterans to ever touch GD.", "Play 2,500 active hours", "prism_mythic", hours, 2500);

        addBadge("death_first_blood", "First Blood", "Deaths", "Common", "Every master starts with a single spike.", "Die 1 time", "obsidian_skull", static_cast<double>(m_totalDeaths), 1);
        addBadge("death_collector_500", "Death Collector", "Deaths", "Uncommon", "Failure is simply calibration.", "Reach 500 deaths", "obsidian_skull", static_cast<double>(m_totalDeaths), 500);
        addBadge("death_thousands_5k", "Thousands of Deaths", "Deaths", "Rare", "Unfazed by impossible timings.", "Reach 5,000 deaths", "shattered_shard", static_cast<double>(m_totalDeaths), 5000);
        addBadge("death_hundred_k", "Immortal Spirit", "Deaths", "Legendary", "One hundred thousand falls — zero surrender.", "Reach 100,000 deaths", "phoenix_crest", static_cast<double>(m_totalDeaths), 100000);

        addBadge("prog_first_complete", "First Victory", "Progression", "Common", "Cleared your first tracked level.", "Complete 1 level", "victory_star", static_cast<double>(m_completedLevels), 1);
        addBadge("prog_pb_breaker", "Momentum", "Progression", "Uncommon", "Five levels conquered and recorded.", "Complete 5 levels", "victory_star", static_cast<double>(m_completedLevels), 5);
        addBadge("prog_demon_slayer", "Demon Slayer", "Progression", "Rare", "Vanquished a Demon level.", "Complete 1 Demon", "demon_crown", static_cast<double>(demonCompleted), 1);
        addBadge("prog_demon_hunter_10", "Abyss Walker", "Progression", "Epic", "Ten Demons beaten and immortalized.", "Complete 10 Demons", "demon_crown", static_cast<double>(demonCompleted), 10);
        addBadge("prog_extreme_conqueror", "Extreme Conqueror", "Progression", "Mythic", "Conquered an Extreme Demon.", "Complete 1 Extreme Demon", "prism_mythic", static_cast<double>(extremeCompleted), 1);

        addBadge("ded_marathon_2h", "Marathon Session", "Dedication", "Rare", "Locked in for two straight hours in one sitting.", "Single session >= 2 hours", "endurance_shield", m_longestSessionSec / 60.0, 120);
        addBadge("ded_night_owl", "Night Owl", "Dedication", "Epic", "Grinding between midnight and dawn.", "Play 2 hours after midnight", "crescent_moon", static_cast<double>(m_nightOwlMinutes), 120);
        addBadge("ded_daily_grinder_7d", "Daily Grinder", "Dedication", "Uncommon", "A full week without missing a day.", "7-day play streak", "flame_crest", static_cast<double>(m_longestStreak), 7);
        addBadge("ded_consistency_king_30d", "Consistency King", "Dedication", "Legendary", "Thirty consecutive days of dedication.", "30-day play streak", "celestial_core", static_cast<double>(m_longestStreak), 30);

        addBadge("lvl_dedicated_10h", "Single-Minded", "Levels", "Epic", "Ten hours poured into mastering one level.", "10 hours on a single level", "prism_focus", maxLevelHours, 10);
        addBadge("lvl_attempt_collector_5k", "Attempt Collector", "Levels", "Rare", "Five thousand runs chasing victory on one level.", "5,000 attempts on one level", "infinity_loop", static_cast<double>(maxLevelAtt), 5000);
        addBadge("lvl_breakthrough_100k_att", "Unrelenting Will", "Levels", "Legendary", "100,000 total attempts across your career.", "100,000 total attempts", "infinity_loop", static_cast<double>(m_totalAttempts), 100000);
        addBadge("lvl_unbreakable_2k_deaths", "Unbreakable", "Levels", "Epic", "Endured over 2,000 deaths on a single level.", "2,000 deaths on one level", "endurance_shield", static_cast<double>(maxLevelDeaths), 2000);
        addBadge("lvl_explorer_50", "Cartographer", "Levels", "Uncommon", "Explored fifty distinct levels in Reverb.", "Play 50 unique levels", "compass_prism", static_cast<double>(m_uniqueLevels), 50);

        // Secret Tier Collectibles
        addBadge("secret_flawless_clear", "Untouchable Run", "Special", "Secret", "Cleared a level cleanly in a zero-death session.", "Beat a level with 0 session deaths", "void_reverb", m_secretFlawlessClear ? 1 : 0, 1);
        addBadge("secret_one_tap", "First-Try Legend", "Special", "Secret", "Walked in and cleared on Attempt 1.", "Beat a level on attempt #1", "void_reverb", m_secretOneTap ? 1 : 0, 1);
        addBadge("secret_practice_architect", "Route Architect", "Special", "Secret", "Mastered every click through disciplined practice.", "Log 100 minutes in Practice mode", "compass_prism", totalPracticeSec / 60.0, 100);
        addBadge("secret_marathon_500", "Relentless Soul", "Special", "Secret", "Five hundred attempts inside a single sitting.", "Reach 500 attempts in one session", "infinity_loop", m_secretMarathon500 ? 500 : 0, 500);

        m_allBadges = badges;
        m_totalBadgesCount = static_cast<int>(badges.size());
        m_unlockedBadgesCount = 0;
        m_showcaseBadgesList.clear();

        for (auto const& b : badges) {
            if (b.unlocked) m_unlockedBadgesCount++;
            if (b.showcased) {
                m_showcaseBadgesList.push_back(QVariantMap{
                    {"badgeId", b.id},
                    {"name", b.name},
                    {"rarity", b.rarity},
                    {"artType", b.artType},
                    {"unlocked", b.unlocked},
                    {"category", b.category}
                });
            }
        }
        if (m_showcaseBadgesList.isEmpty()) {
            for (auto const& b : badges) {
                if (b.unlocked) {
                    m_showcaseBadgesList.push_back(QVariantMap{
                        {"badgeId", b.id},
                        {"name", b.name},
                        {"rarity", b.rarity},
                        {"artType", b.artType},
                        {"unlocked", b.unlocked},
                        {"category", b.category}
                    });
                    if (m_showcaseBadgesList.size() >= 4) break;
                }
            }
        }

        m_badgesModel.setItems(badges);
    }

    QVariantList LifeBackend::getRaritySummary() const {
        static const QStringList order = {"Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic", "Secret"};
        QVariantList out;
        for (auto const& rar : order) {
            int unlocked = 0;
            int total = 0;
            for (auto const& b : m_allBadges) {
                if (b.rarity == rar) {
                    total++;
                    if (b.unlocked) unlocked++;
                }
            }
            out.push_back(QVariantMap{
                {"rarity", rar},
                {"unlocked", unlocked},
                {"total", total}
            });
        }
        return out;
    }

    QVariantList LifeBackend::getThemesCatalog() const {
        return {
            QVariantMap{{"name", "Liquid Glass"}, {"subtitle", "Signal Tide ocean glass"},  {"bgHex", "#17283C"}, {"surfaceHex", "#20354B"}, {"accentHex", "#F07842"}, {"secondaryHex", "#49A9E0"}, {"isLight", false}},
            QVariantMap{{"name", "Midnight"},     {"subtitle", "Deep nocturnal indigo"},    {"bgHex", "#050816"}, {"surfaceHex", "#101735"}, {"accentHex", "#7C9EFF"}, {"secondaryHex", "#A388FF"}, {"isLight", false}},
            QVariantMap{{"name", "Arctic"},       {"subtitle", "Cool glacier frost"},       {"bgHex", "#E8EFF7"}, {"surfaceHex", "#FFFFFF"}, {"accentHex", "#007AFF"}, {"secondaryHex", "#2DB5D8"}, {"isLight", true}},
            QVariantMap{{"name", "Obsidian"},     {"subtitle", "High-contrast carbon"},     {"bgHex", "#070709"}, {"surfaceHex", "#141418"}, {"accentHex", "#E2E8F0"}, {"secondaryHex", "#64748B"}, {"isLight", false}},
            QVariantMap{{"name", "Aurora"},       {"subtitle", "Borealis spectral wash"},   {"bgHex", "#071318"}, {"surfaceHex", "#10242C"}, {"accentHex", "#47DF8C"}, {"secondaryHex", "#A388FF"}, {"isLight", false}},
            QVariantMap{{"name", "Neon"},         {"subtitle", "Energetic synth glow"},     {"bgHex", "#0D0618"}, {"surfaceHex", "#1C1030"}, {"accentHex", "#FF5EDB"}, {"secondaryHex", "#00F5D4"}, {"isLight", false}},
            QVariantMap{{"name", "Crimson Dusk"}, {"subtitle", "Velvet ember & rosewood"},  {"bgHex", "#1E0B14"}, {"surfaceHex", "#331422"}, {"accentHex", "#FB7185"}, {"secondaryHex", "#F43F5E"}, {"isLight", false}},
            QVariantMap{{"name", "Emerald Mist"}, {"subtitle", "Deep forest & jade glass"}, {"bgHex", "#071C17"}, {"surfaceHex", "#0F3028"}, {"accentHex", "#34D399"}, {"secondaryHex", "#2DD4BF"}, {"isLight", false}},
            QVariantMap{{"name", "Solaris"},      {"subtitle", "Warm amber & bronze glow"}, {"bgHex", "#1C140A"}, {"surfaceHex", "#2E2112"}, {"accentHex", "#FBBF24"}, {"secondaryHex", "#F59E0B"}, {"isLight", false}},
            QVariantMap{{"name", "Minimal"},      {"subtitle", "Restrained low-glare slate"},{"bgHex", "#111318"}, {"surfaceHex", "#1C2027"}, {"accentHex", "#8FA3BF"}, {"secondaryHex", "#5B6B82"}, {"isLight", false}}
        };
    }

    QVariantMap LifeBackend::getTodaySummary() const {
        // Today's numbers next to the average of the days you actually played,
        // which is a fairer "normal day" than dividing by the calendar.
        QDate const today = QDate::currentDate();
        double todaySec = 0.0;
        qint64 todayAttempts = 0;
        qint64 todayDeaths = 0;
        if (auto it = m_daily.find(today.toString("yyyy-MM-dd")); it != m_daily.end()) {
            todaySec = it->second.playtimeSec;
            todayAttempts = it->second.attempts;
            todayDeaths = it->second.deaths;
        }

        double activeSec = 0.0;
        int activeDays = 0;
        for (auto const& [date, bucket] : m_daily) {
            if (bucket.playtimeSec < 60.0) continue;
            activeSec += bucket.playtimeSec;
            ++activeDays;
        }
        double const avgSec = activeDays > 0 ? activeSec / activeDays : 0.0;

        double weekSec = 0.0;
        double lastWeekSec = 0.0;
        for (int i = 0; i < 7; ++i) {
            if (auto it = m_daily.find(today.addDays(-i).toString("yyyy-MM-dd")); it != m_daily.end())
                weekSec += it->second.playtimeSec;
            if (auto it = m_daily.find(today.addDays(-7 - i).toString("yyyy-MM-dd")); it != m_daily.end())
                lastWeekSec += it->second.playtimeSec;
        }

        return {
            {"playtimeSec", todaySec},
            {"attempts", todayAttempts},
            {"deaths", todayDeaths},
            {"averageSec", avgSec},
            {"activeDays", activeDays},
            // 0..1 share of a normal day already played (capped for the ring).
            {"dayProgress", avgSec > 0.0 ? std::min(1.0, todaySec / avgSec) : (todaySec > 0.0 ? 1.0 : 0.0)},
            {"weekSec", weekSec},
            {"lastWeekSec", lastWeekSec},
            {"survival", todayAttempts > 0 ? 1.0 - std::min(1.0, double(todayDeaths) / double(todayAttempts)) : 0.0}
        };
    }

    QVariantList LifeBackend::getActivitySeries(int rangeMode) const {
        QVariantList out;
        QDate today = QDate::currentDate();

        if (rangeMode == 0 || rangeMode == 1) {
            int days = (rangeMode == 0) ? 7 : 30;
            for (int i = days - 1; i >= 0; --i) {
                QDate d = today.addDays(-i);
                QString key = d.toString("yyyy-MM-dd");
                auto it = m_daily.find(key);
                double sec = (it != m_daily.end()) ? it->second.playtimeSec : 0.0;
                qint64 deaths = (it != m_daily.end()) ? it->second.deaths : 0;
                qint64 att = (it != m_daily.end()) ? it->second.attempts : 0;
                out.push_back(QVariantMap{
                    {"label", d.toString(rangeMode == 0 ? "ddd" : "d MMM")},
                    {"date", key},
                    {"hours", sec / 3600.0},
                    {"deaths", deaths},
                    {"attempts", att}
                });
            }
        } else if (rangeMode == 2) {
            for (int m = 11; m >= 0; --m) {
                QDate mDate = QDate(today.year(), today.month(), 1).addMonths(-m);
                QString prefix = mDate.toString("yyyy-MM");
                double sec = 0.0;
                qint64 deaths = 0;
                qint64 att = 0;
                for (auto const& [k, v] : m_daily) {
                    if (k.startsWith(prefix)) {
                        sec += v.playtimeSec;
                        deaths += v.deaths;
                        att += v.attempts;
                    }
                }
                out.push_back(QVariantMap{
                    {"label", mDate.toString("MMM yy")},
                    {"date", prefix},
                    {"hours", sec / 3600.0},
                    {"deaths", deaths},
                    {"attempts", att}
                });
            }
        } else {
            std::map<QString, DailyBucket> byMonth;
            for (auto const& [k, v] : m_daily) {
                QString ym = k.left(7);
                byMonth[ym].playtimeSec += v.playtimeSec;
                byMonth[ym].deaths += v.deaths;
                byMonth[ym].attempts += v.attempts;
            }
            for (auto const& [ym, v] : byMonth) {
                out.push_back(QVariantMap{
                    {"label", ym},
                    {"date", ym},
                    {"hours", v.playtimeSec / 3600.0},
                    {"deaths", v.deaths},
                    {"attempts", v.attempts}
                });
            }
        }
        return out;
    }

    QVariantList LifeBackend::getHeatmapData() const {
        QVariantList out;
        QDate today = QDate::currentDate();
        constexpr int totalDays = 182;
        double maxSec = 60.0;
        for (int i = totalDays - 1; i >= 0; --i) {
            QString key = today.addDays(-i).toString("yyyy-MM-dd");
            if (auto it = m_daily.find(key); it != m_daily.end()) {
                maxSec = std::max(maxSec, it->second.playtimeSec);
            }
        }
        for (int i = totalDays - 1; i >= 0; --i) {
            QDate d = today.addDays(-i);
            QString key = d.toString("yyyy-MM-dd");
            auto it = m_daily.find(key);
            double sec = (it != m_daily.end()) ? it->second.playtimeSec : 0.0;
            qint64 att = (it != m_daily.end()) ? it->second.attempts : 0;
            qint64 deaths = (it != m_daily.end()) ? it->second.deaths : 0;
            double intensity = (sec <= 0.0) ? 0.0 : std::clamp(0.2 + 0.8 * (sec / maxSec), 0.2, 1.0);
            out.push_back(QVariantMap{
                {"date", key},
                {"displayDate", d.toString("MMM d, yyyy")},
                {"durationText", formatDuration(sec)},
                {"intensity", intensity},
                {"attempts", att},
                {"deaths", deaths}
            });
        }
        return out;
    }

    QVariantList LifeBackend::getMilestonesList() const {
        double hrs = totalHours();
        QVariantList list;
        auto addM = [&](QString title, QString sub, double cur, double tgt, QString unit) {
            list.push_back(QVariantMap{
                {"title", title},
                {"subtitle", sub},
                {"reached", cur >= tgt},
                {"progress", std::clamp(cur / tgt, 0.0, 1.0)},
                {"valueText", QString("%1 / %2 %3").arg(static_cast<qint64>(std::min(cur, tgt))).arg(static_cast<qint64>(tgt)).arg(unit)}
            });
        };
        addM("First Hour Played", "1 hour milestone", hrs, 1, "h");
        addM("10 Hours Played", "10 hour milestone", hrs, 10, "h");
        addM("100 Hours Played", "100 hour milestone", hrs, 100, "h");
        addM("500 Hours Played", "500 hour milestone", hrs, 500, "h");
        addM("1,000 Hours Played", "1,000 hour milestone", hrs, 1000, "h");
        addM("10,000 Attempts", "10k career attempts", static_cast<double>(m_totalAttempts), 10000, "att");
        addM("100,000 Attempts", "100k career attempts", static_cast<double>(m_totalAttempts), 100000, "att");
        addM("10,000 Deaths", "10k total deaths", static_cast<double>(m_totalDeaths), 10000, "deaths");
        addM("First Level Completed", "Clear any level in Normal mode", static_cast<double>(m_completedLevels), 1, "lvl");
        return list;
    }

    QVariantList LifeBackend::getRecordsList() const {
        double maxDaySec = 0.0;
        QString maxDayDate = "—";
        std::map<QString, double> monthly;
        for (auto const& [k, v] : m_daily) {
            if (v.playtimeSec > maxDaySec) {
                maxDaySec = v.playtimeSec;
                maxDayDate = k;
            }
            monthly[k.left(7)] += v.playtimeSec;
        }
        double maxMonthSec = 0.0;
        QString maxMonthName = "—";
        for (auto const& [m, sec] : monthly) {
            if (sec > maxMonthSec) {
                maxMonthSec = sec;
                maxMonthName = m;
            }
        }
        double highestPct = 0.0;
        QString highestLvl = "—";
        qint64 mostAtt = 0;
        QString mostAttLvl = "—";
        for (auto const& l : m_allLevels) {
            if (l.bestNormalPct > highestPct) {
                highestPct = l.bestNormalPct;
                highestLvl = l.name;
            }
            if (l.attempts > mostAtt) {
                mostAtt = l.attempts;
                mostAttLvl = l.name;
            }
        }

        return {
            QVariantMap{{"title", "Highest Percentage"}, {"value", QString("%1%").arg(highestPct, 0, 'f', 1)}, {"detail", highestLvl}},
            QVariantMap{{"title", "Most Attempts (Level)"}, {"value", QString::number(mostAtt)}, {"detail", mostAttLvl}},
            QVariantMap{{"title", "Most Deaths (Level)"}, {"value", QString::number(m_mostDeathsCount)}, {"detail", m_mostDeathsLevel}},
            QVariantMap{{"title", "Longest Session"}, {"value", formatDuration(m_longestSessionSec)}, {"detail", "Single uninterrupted level session"}},
            QVariantMap{{"title", "Most Active Day"}, {"value", formatDuration(maxDaySec)}, {"detail", maxDayDate}},
            QVariantMap{{"title", "Most Active Month"}, {"value", formatDuration(maxMonthSec)}, {"detail", maxMonthName}},
            QVariantMap{{"title", "Longest Daily Streak"}, {"value", QString("%1 days").arg(m_longestStreak)}, {"detail", QString("Current: %1 days").arg(m_currentStreak)}}
        };
    }

    QVariantList LifeBackend::getInsightsList() const {
        QVariantList out;
        if (m_daily.empty()) {
            out.push_back(QVariantMap{
                {"title", "Start Playing to Unlock Insights"},
                {"headline", "No Sessions Yet"},
                {"detail", "Play any level with Reverb v1.1.4 loaded — playtime, efficiency trends, weekday patterns, and comparisons appear automatically."}
            });
            return out;
        }

        std::map<QString, double> monthly;
        QString bestDay = "—";
        double bestDaySec = 0.0;
        QDate prevDate;
        int longestBreakDays = 0;
        QString breakSpan = "No breaks recorded";

        double weekdayTotals[7]{};
        static const char* weekdayNames[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

        for (auto const& [k, v] : m_daily) {
            monthly[k.left(7)] += v.playtimeSec;
            if (v.playtimeSec > bestDaySec) {
                bestDaySec = v.playtimeSec;
                bestDay = k;
            }
            QDate cur = QDate::fromString(k, "yyyy-MM-dd");
            if (cur.isValid()) {
                int wd = cur.dayOfWeek() - 1;
                if (wd >= 0 && wd < 7) weekdayTotals[wd] += v.playtimeSec;
                if (prevDate.isValid()) {
                    int gap = static_cast<int>(prevDate.daysTo(cur)) - 1;
                    if (gap > longestBreakDays) {
                        longestBreakDays = gap;
                        breakSpan = QString("%1 to %2").arg(prevDate.toString("MMM d"), cur.toString("MMM d, yyyy"));
                    }
                }
                prevDate = cur;
            }
        }

        int peakWd = 0;
        for (int i = 1; i < 7; ++i) {
            if (weekdayTotals[i] > weekdayTotals[peakWd]) peakWd = i;
        }

        QString topMonth = "—";
        double topMonthSec = 0.0;
        for (auto const& [m, sec] : monthly) {
            if (sec > topMonthSec) {
                topMonthSec = sec;
                topMonth = m;
            }
        }

        double avgDaily = m_totalPlaytimeSec / std::max<int>(1, static_cast<int>(m_daily.size()));
        QString curYm = QDate::currentDate().toString("yyyy-MM");
        QString prevYm = QDate::currentDate().addMonths(-1).toString("yyyy-MM");
        double curM = monthly.count(curYm) ? monthly[curYm] : 0.0;
        double prevM = monthly.count(prevYm) ? monthly[prevYm] : 0.0;
        QString momText = prevM > 60.0
            ? QString("%1%2% vs last month").arg(curM >= prevM ? "+" : "").arg(((curM - prevM) / prevM) * 100.0, 0, 'f', 0)
            : QString("%1 this month").arg(formatDuration(curM));

        out.push_back(QVariantMap{{"title", "Peak Day of Week"}, {"headline", QString(weekdayNames[peakWd]) + "days"}, {"detail", QString("%1 total playtime logged on %2days").arg(formatDuration(weekdayTotals[peakWd]), weekdayNames[peakWd])}});
        out.push_back(QVariantMap{{"title", "Most Active Month"}, {"headline", topMonth}, {"detail", QString("%1 logged during your peak month").arg(formatDuration(topMonthSec))}});
        out.push_back(QVariantMap{{"title", "Most Played Day"}, {"headline", bestDay}, {"detail", QString("Single-day record of %1").arg(formatDuration(bestDaySec))}});
        out.push_back(QVariantMap{{"title", "Average Daily Playtime"}, {"headline", formatDuration(avgDaily)}, {"detail", QString("Averaged across %1 active days").arg(m_daily.size())}});
        out.push_back(QVariantMap{{"title", "Longest Break"}, {"headline", QString("%1 days").arg(longestBreakDays)}, {"detail", breakSpan}});
        out.push_back(QVariantMap{{"title", "Monthly Trend"}, {"headline", momText}, {"detail", QString("Current month: %1 · Previous: %2").arg(formatDuration(curM), formatDuration(prevM))}});

        return out;
    }

    QVariantMap LifeBackend::getInsightsComparison() const {
        QDate today = QDate::currentDate();
        double last7Sec = 0.0, prev7Sec = 0.0;
        qint64 last7Att = 0, prev7Att = 0;
        for (int i = 0; i < 7; ++i) {
            if (auto it = m_daily.find(today.addDays(-i).toString("yyyy-MM-dd")); it != m_daily.end()) {
                last7Sec += it->second.playtimeSec;
                last7Att += it->second.attempts;
            }
            if (auto it = m_daily.find(today.addDays(-7 - i).toString("yyyy-MM-dd")); it != m_daily.end()) {
                prev7Sec += it->second.playtimeSec;
                prev7Att += it->second.attempts;
            }
        }

        double weekDelta = prev7Sec > 30.0 ? ((last7Sec - prev7Sec) / prev7Sec) * 100.0 : (last7Sec > 0 ? 100.0 : 0.0);

        double normalSec = 0.0, practiceSec = 0.0;
        QVector<LevelEntry> sorted = m_allLevels;
        std::sort(sorted.begin(), sorted.end(), [](auto const& a, auto const& b) {
            return a.totalPlaytimeSec > b.totalPlaytimeSec;
        });
        for (auto const& l : m_allLevels) {
            normalSec += l.normalPlaytimeSec;
            practiceSec += l.practicePlaytimeSec;
        }
        double modeSum = std::max(1.0, normalSec + practiceSec);

        double weekdaySec[7]{};
        for (auto const& [k, v] : m_daily) {
            QDate d = QDate::fromString(k, "yyyy-MM-dd");
            if (d.isValid()) {
                int idx = d.dayOfWeek() - 1;
                if (idx >= 0 && idx < 7) weekdaySec[idx] += v.playtimeSec;
            }
        }
        static const char* wdNames[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
        QVariantList wdList;
        for (int i = 0; i < 7; ++i) {
            wdList.push_back(QVariantMap{
                {"label", QString(wdNames[i])},
                {"hours", weekdaySec[i] / 3600.0},
                {"durationText", formatDuration(weekdaySec[i])}
            });
        }

        QVariantList topLevels;
        for (int i = 0; i < std::min<int>(5, sorted.size()); ++i) {
            auto const& l = sorted[i];
            topLevels.push_back(QVariantMap{
                {"name", l.name},
                {"difficulty", l.effectiveDifficulty()},
                {"isDemon", l.isDemon},
                {"hours", l.totalPlaytimeSec / 3600.0},
                {"durationText", formatDuration(l.totalPlaytimeSec)},
                {"attempts", l.attempts},
                {"deaths", l.deaths},
                {"bestPct", l.bestNormalPct},
                {"completed", l.completed}
            });
        }

        double avgAttSess = m_allSessions.isEmpty() ? 0.0 : (static_cast<double>(m_totalAttempts) / m_allSessions.size());
        double deathsPerHr = m_totalPlaytimeSec > 60.0 ? (m_totalDeaths / (m_totalPlaytimeSec / 3600.0)) : 0.0;
        double compRate = m_uniqueLevels > 0 ? (100.0 * m_completedLevels / m_uniqueLevels) : 0.0;

        return QVariantMap{
            {"hasData", !m_daily.empty() || !m_allLevels.isEmpty()},
            {"last7Hours", last7Sec / 3600.0},
            {"prev7Hours", prev7Sec / 3600.0},
            {"last7Text", formatDuration(last7Sec)},
            {"prev7Text", formatDuration(prev7Sec)},
            {"last7Attempts", last7Att},
            {"prev7Attempts", prev7Att},
            {"weekDeltaPct", weekDelta},
            {"normalShare", normalSec / modeSum},
            {"normalText", formatDuration(normalSec)},
            {"practiceText", formatDuration(practiceSec)},
            {"avgAttemptsPerSession", avgAttSess},
            {"deathsPerHour", deathsPerHr},
            {"completionRatePct", compRate},
            {"weekdays", wdList},
            {"topLevels", topLevels}
        };
    }
}
