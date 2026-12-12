#include "../../include/life_core_api.hpp"
#include "LifeBackend.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QOpenGLFunctions>
#include <QPointer>
#include <QFont>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickGraphicsDevice>
#include <QQuickItem>
#include <QQuickRenderControl>
#include <QQuickRenderTarget>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QTextStream>
#include <QWheelEvent>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
    QMutex g_logMutex;
    QString g_logFilePath;

    void lifeCoreMessageHandler(QtMsgType type, const QMessageLogContext&, const QString& msg) {
        if (type == QtDebugMsg) return;
        QMutexLocker lock(&g_logMutex);
        if (g_logFilePath.isEmpty()) return;
        QFile f(g_logFilePath);
        if (f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            QTextStream out(&f);
            out << QDateTime::currentDateTime().toString(Qt::ISODate) << " ";
            switch (type) {
                case QtWarningMsg: out << "[WARN] "; break;
                case QtCriticalMsg: out << "[CRIT] "; break;
                case QtFatalMsg: out << "[FATAL] "; break;
                default: out << "[INFO] "; break;
            }
            out << msg << "\n";
        }
    }

    struct WglRestoreGuard {
        HGLRC prevCtx = nullptr;
        HDC prevDc = nullptr;
        WglRestoreGuard() {
            prevCtx = wglGetCurrentContext();
            prevDc = wglGetCurrentDC();
        }
        ~WglRestoreGuard() {
            if (prevCtx && prevDc) {
                wglMakeCurrent(prevDc, prevCtx);
            }
        }
    };

    struct LifeCoreState {
        std::unique_ptr<QGuiApplication> app;
        std::unique_ptr<lifeui::LifeBackend> backend;
        std::unique_ptr<QOpenGLContext> glContext;
        std::unique_ptr<QOffscreenSurface> offscreen;
        std::unique_ptr<QQuickRenderControl> renderControl;
        std::unique_ptr<QQuickWindow> quickWindow;
        std::unique_ptr<QQmlEngine> qmlEngine;
        std::unique_ptr<QQmlComponent> qmlComponent;
        QQuickItem* rootItem = nullptr;
        std::unique_ptr<QOpenGLFramebufferObject> fbo;
        std::vector<uint8_t> rgbaBuffer;
        struct ReadbackSlot {
            GLuint buffer = 0;
            GLsync fence = nullptr;
            bool pending = false;
        };
        std::array<ReadbackSlot, 2> readbackSlots{};
        size_t nextReadbackSlot = 0;
        bool asyncReadback = false;
        size_t readbackBytes = 0;
        int width = 0;
        int height = 0;
        int frameWidth = 0;
        int frameHeight = 0;
        bool renderDirty = true;
        bool initialized = false;
        QPointer<QQuickItem> scrollTargetItem;
        double scrollTargetY = 0.0;
        bool scrollAnimating = false;
        QElapsedTimer scrollTimer;
    };

    QQuickItem* findScrollableFlickableAt(QQuickItem* item, QPointF const& scenePos) {
        if (!item || !item->isVisible() || item->opacity() <= 0.01) return nullptr;
        auto const children = item->childItems();
        for (int i = static_cast<int>(children.size()) - 1; i >= 0; --i) {
            if (QQuickItem* hit = findScrollableFlickableAt(children[i], scenePos)) {
                return hit;
            }
        }
        if (item->inherits("QQuickFlickable")) {
            QRectF bounds(item->mapToScene(QPointF(0.0, 0.0)), QSizeF(item->width(), item->height()));
            if (bounds.contains(scenePos)) {
                double ch = item->property("contentHeight").toDouble();
                if (ch > item->height() + 1.0) {
                    return item;
                }
            }
        }
        return nullptr;
    }

    LifeCoreState* g_state = nullptr;
    constexpr float kLifeRenderScale = 1.0f;

    Qt::MouseButtons toQtButtons(int mask) {
        Qt::MouseButtons out = Qt::NoButton;
        if (mask & 1) out |= Qt::LeftButton;
        if (mask & 2) out |= Qt::RightButton;
        if (mask & 4) out |= Qt::MiddleButton;
        return out;
    }

    Qt::MouseButton toQtButton(int btn) {
        switch (btn) {
            case 0: return Qt::LeftButton;
            case 1: return Qt::RightButton;
            case 2: return Qt::MiddleButton;
            default: return Qt::NoButton;
        }
    }

    Qt::KeyboardModifiers toQtMods(int mods) {
        Qt::KeyboardModifiers out = Qt::NoModifier;
        if (mods & 1) out |= Qt::ShiftModifier;
        if (mods & 2) out |= Qt::ControlModifier;
        if (mods & 4) out |= Qt::AltModifier;
        return out;
    }
}

extern "C" __declspec(dllexport) bool life_core_init(const wchar_t* dataFilePath, const wchar_t* lifeDir, int viewportW, int viewportH, const char* version) {
    if (g_state && g_state->initialized) return true;
    if (!dataFilePath || !lifeDir) return false;

    // Take the host's actual backbuffer size before QML creates its text and
    // layout tree. It avoids a 1280x720 first pass on ultrawide displays.
    viewportW = std::clamp(viewportW, 1, 8192);
    viewportH = std::clamp(viewportH, 1, 8192);

    WglRestoreGuard wglGuard;
    auto st = std::make_unique<LifeCoreState>();

    QString dataPath = QString::fromWCharArray(dataFilePath);
    QString lifeRoot = QString::fromWCharArray(lifeDir);

    QFileInfo dataInfo(dataPath);
    QDir().mkpath(dataInfo.absolutePath());
    g_logFilePath = dataInfo.absolutePath() + "/reverb_life_ui.log";
    qInstallMessageHandler(lifeCoreMessageHandler);

    // Ensure Windows finds Qt6*.dll next to ReverbLifeCore.dll when loading QML/platform plugins
    {
        std::wstring lifeDirW(lifeDir);
        DWORD curLen = GetEnvironmentVariableW(L"PATH", nullptr, 0);
        std::wstring newPath = lifeDirW;
        if (curLen > 0) {
            std::wstring curPath(curLen, L'\0');
            GetEnvironmentVariableW(L"PATH", curPath.data(), curLen);
            if (!curPath.empty() && curPath.back() == L'\0') curPath.pop_back();
            newPath += L";" + curPath;
        }
        SetEnvironmentVariableW(L"PATH", newPath.c_str());
    }

    qputenv("QT_QPA_PLATFORM", "windows");
    qputenv("QT_PLUGIN_PATH", QFile::encodeName(lifeRoot));
    qputenv("QML_IMPORT_PATH", QFile::encodeName(lifeRoot + "/qml"));
    qputenv("QML2_IMPORT_PATH", QFile::encodeName(lifeRoot + "/qml"));

    QCoreApplication::setAttribute(Qt::AA_PluginApplication, true);
    QCoreApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings, true);
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QQuickStyle::setStyle("Basic");

    if (!QCoreApplication::instance()) {
        static char arg0[] = "ReverbLife";
        static char* argv[] = { arg0, nullptr };
        static int argc = 1;
        st->app = std::make_unique<QGuiApplication>(argc, argv);
        st->app->setOrganizationName("Reverb");
        st->app->setApplicationName("ReverbLife");
        st->app->setQuitOnLastWindowClosed(false);
        st->app->setFont(QFont(QStringLiteral("Segoe UI"), 10));
    } else if (!qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
        qCritical("ReverbLifeCore: another Qt Core application exists without a GUI application; refusing unsafe Qt Quick initialization");
        return false;
    }

    QCoreApplication::addLibraryPath(lifeRoot);
    QCoreApplication::addLibraryPath(lifeRoot + "/plugins");

    QSurfaceFormat fmt;
    fmt.setRenderableType(QSurfaceFormat::OpenGL);
    fmt.setDepthBufferSize(24);
    fmt.setStencilBufferSize(8);
    fmt.setAlphaBufferSize(8);
    fmt.setSamples(0);

    st->glContext = std::make_unique<QOpenGLContext>();
    st->glContext->setFormat(fmt);
    if (!st->glContext->create()) {
        qWarning("ReverbLifeCore: Failed to create QOpenGLContext");
        return false;
    }

    st->offscreen = std::make_unique<QOffscreenSurface>();
    st->offscreen->setFormat(st->glContext->format());
    st->offscreen->create();
    if (!st->offscreen->isValid()) {
        qWarning("ReverbLifeCore: QOffscreenSurface invalid");
        return false;
    }

    if (!st->glContext->makeCurrent(st->offscreen.get())) {
        qWarning("ReverbLifeCore: Failed to make offscreen OpenGL context current");
        return false;
    }

    auto* gl = st->glContext->extraFunctions();
    gl->initializeOpenGLFunctions();
    auto const format = st->glContext->format();
    bool const hasSyncObjects = format.majorVersion() > 3 ||
        (format.majorVersion() == 3 && format.minorVersion() >= 2) ||
        st->glContext->hasExtension(QByteArrayLiteral("GL_ARB_sync"));
    if (hasSyncObjects) {
        std::array<GLuint, 2> buffers{};
        gl->glGenBuffers(static_cast<GLsizei>(buffers.size()), buffers.data());
        for (size_t i = 0; i < buffers.size(); ++i)
            st->readbackSlots[i].buffer = buffers[i];
        st->asyncReadback = buffers[0] != 0 && buffers[1] != 0;
        if (!st->asyncReadback) {
            gl->glDeleteBuffers(static_cast<GLsizei>(buffers.size()), buffers.data());
            for (auto& slot : st->readbackSlots) slot.buffer = 0;
        }
    }

    st->backend = std::make_unique<lifeui::LifeBackend>(dataPath);
    st->backend->setViewportSize(viewportW, viewportH);
    st->renderControl = std::make_unique<QQuickRenderControl>();
    st->quickWindow = std::make_unique<QQuickWindow>(st->renderControl.get());
    st->quickWindow->setColor(Qt::transparent);
    st->quickWindow->setGeometry(0, 0, viewportW, viewportH);
    st->quickWindow->setGraphicsDevice(QQuickGraphicsDevice::fromOpenGLContext(st->glContext.get()));

    if (!st->renderControl->initialize()) {
        qWarning("ReverbLifeCore: QQuickRenderControl::initialize() failed");
        st->glContext->doneCurrent();
        return false;
    }

    st->qmlEngine = std::make_unique<QQmlEngine>();
    st->qmlEngine->addImportPath(lifeRoot + "/qml");
    st->qmlEngine->rootContext()->setContextProperty("LifeBackend", st->backend.get());
    st->qmlEngine->rootContext()->setContextProperty("ReverbVersion", QString::fromUtf8(version));

    st->qmlComponent = std::make_unique<QQmlComponent>(
        st->qmlEngine.get(),
        QUrl(QStringLiteral("qrc:/qt/qml/Reverb/Life/qml/main.qml"))
    );
    if (st->qmlComponent->isError()) {
        for (auto const& err : st->qmlComponent->errors()) {
            qWarning() << "QML Load Error:" << err.toString();
        }
        st->glContext->doneCurrent();
        return false;
    }

    QObject* created = st->qmlComponent->create();
    if (!created) {
        for (auto const& err : st->qmlComponent->errors()) {
            qWarning() << "QML Create Error:" << err.toString();
        }
        st->glContext->doneCurrent();
        return false;
    }
    st->rootItem = qobject_cast<QQuickItem*>(created);
    if (!st->rootItem) {
        qWarning("ReverbLifeCore: main.qml root must be a QQuickItem");
        delete created;
        st->glContext->doneCurrent();
        return false;
    }
    st->rootItem->setParentItem(st->quickWindow->contentItem());
    st->rootItem->setSize(QSizeF(viewportW, viewportH));

    LifeCoreState* rawState = st.get();
    QObject::connect(st->renderControl.get(), &QQuickRenderControl::renderRequested, st->quickWindow.get(), [rawState]() {
        rawState->renderDirty = true;
    });
    QObject::connect(st->renderControl.get(), &QQuickRenderControl::sceneChanged, st->quickWindow.get(), [rawState]() {
        rawState->renderDirty = true;
    });

    st->glContext->doneCurrent();
    st->initialized = true;
    g_state = st.release();
    return true;
}

extern "C" __declspec(dllexport) void life_core_shutdown() {
    if (!g_state) return;
    WglRestoreGuard wglGuard;
    if (g_state->glContext && g_state->offscreen) {
        g_state->glContext->makeCurrent(g_state->offscreen.get());
    }
    if (g_state->glContext && g_state->glContext->isValid()) {
        auto* gl = g_state->glContext->extraFunctions();
        for (auto& slot : g_state->readbackSlots) {
            if (slot.fence) gl->glDeleteSync(slot.fence);
            if (slot.buffer) gl->glDeleteBuffers(1, &slot.buffer);
            slot = {};
        }
    }
    g_state->fbo.reset();
    delete g_state->rootItem;
    g_state->rootItem = nullptr;
    g_state->qmlComponent.reset();
    g_state->qmlEngine.reset();
    g_state->quickWindow.reset();
    g_state->renderControl.reset();
    if (g_state->glContext) {
        g_state->glContext->doneCurrent();
    }
    g_state->offscreen.reset();
    g_state->glContext.reset();
    g_state->backend.reset();
    g_state->app.reset();
    delete g_state;
    g_state = nullptr;
}

extern "C" __declspec(dllexport) void life_core_set_open(bool open) {
    if (!g_state || !g_state->backend) return;
    if (open) {
        g_state->backend->setPanelVisibleState(true);
        if (g_state->rootItem) {
            g_state->rootItem->forceActiveFocus();
        }
        // Call the QML transition directly. This path is also used by host
        // hotkeys, where relying only on a QML signal connection can leave
        // the overlay visible but unable to close after focus changes.
        if (!g_state->rootItem || !QMetaObject::invokeMethod(
                g_state->rootItem, "openDashboard", Qt::DirectConnection)) {
            emit g_state->backend->openRequested();
        }
    } else {
        if (!g_state->rootItem || !QMetaObject::invokeMethod(
                g_state->rootItem, "closeDashboardAnimated", Qt::DirectConnection)) {
            emit g_state->backend->closeRequested();
        }
    }
    g_state->renderDirty = true;
}

extern "C" __declspec(dllexport) void life_core_toggle() {
    if (!g_state || !g_state->backend) return;
    if (g_state->rootItem) {
        g_state->rootItem->forceActiveFocus();
    }
    // Let QML handle an in-flight close animation or minimized panel as well
    // as the ordinary open/close case, without depending on signal delivery.
    if (!g_state->rootItem || !QMetaObject::invokeMethod(
            g_state->rootItem, "toggleFromShortcut", Qt::DirectConnection)) {
        emit g_state->backend->toggleRequested();
    }
    g_state->renderDirty = true;
}

extern "C" __declspec(dllexport) bool life_core_is_visible() {
    if (!g_state || !g_state->backend) return false;
    return g_state->backend->panelVisible();
}

extern "C" __declspec(dllexport) void life_core_notify_reload() {
    if (!g_state || !g_state->backend) return;
    g_state->backend->reloadData();
    g_state->renderDirty = true;
}

extern "C" __declspec(dllexport) bool life_core_tick_and_render(int viewportW, int viewportH, float dpr, LifeCoreFrame* outFrame) {
    (void)dpr;
    if (!g_state || !g_state->initialized || !outFrame) return false;
    outFrame->dirty = false;
    outFrame->width = g_state->frameWidth;
    outFrame->height = g_state->frameHeight;
    outFrame->rgba = g_state->rgbaBuffer.empty() ? nullptr : g_state->rgbaBuffer.data();

    if (viewportW > 0 && viewportH > 0) {
        if (g_state->width != viewportW || g_state->height != viewportH) {
            g_state->width = viewportW;
            g_state->height = viewportH;
            g_state->backend->setViewportSize(viewportW, viewportH);
            g_state->quickWindow->setGeometry(0, 0, viewportW, viewportH);
            if (g_state->rootItem) {
                g_state->rootItem->setSize(QSizeF(viewportW, viewportH));
            }
            g_state->renderDirty = true;
        }
    }

    QCoreApplication::processEvents(QEventLoop::AllEvents, 1);

    if (!g_state->backend->panelVisible()) {
        g_state->scrollAnimating = false;
        return true;
    }

    if (g_state->scrollAnimating) {
        if (!g_state->scrollTargetItem) {
            g_state->scrollAnimating = false;
        } else {
            qint64 ms = g_state->scrollTimer.restart();
            double dt = std::clamp(static_cast<double>(ms) / 1000.0, 0.001, 0.05);
            double curY = g_state->scrollTargetItem->property("contentY").toDouble();
            double diff = g_state->scrollTargetY - curY;
            if (std::abs(diff) <= 0.5) {
                g_state->scrollTargetItem->setProperty("contentY", g_state->scrollTargetY);
                g_state->scrollAnimating = false;
            } else {
                double alpha = 1.0 - std::exp(-18.0 * dt);
                g_state->scrollTargetItem->setProperty("contentY", curY + diff * alpha);
            }
            g_state->renderDirty = true;
        }
    }

    bool const shouldRenderScene = g_state->renderDirty && g_state->width > 0 && g_state->height > 0;
    bool const hasPendingReadback = g_state->asyncReadback && std::any_of(
        g_state->readbackSlots.begin(), g_state->readbackSlots.end(),
        [](LifeCoreState::ReadbackSlot const& slot) { return slot.pending; }
    );
    if (!shouldRenderScene && !hasPendingReadback) {
        return true;
    }

    WglRestoreGuard wglGuard;
    if (!g_state->glContext->makeCurrent(g_state->offscreen.get())) {
        return false;
    }

    auto const renderWidth = std::max(1, static_cast<int>(std::lround(g_state->width * kLifeRenderScale)));
    auto const renderHeight = std::max(1, static_cast<int>(std::lround(g_state->height * kLifeRenderScale)));
    if (!g_state->fbo || g_state->fbo->width() != renderWidth || g_state->fbo->height() != renderHeight) {
        QOpenGLFramebufferObjectFormat fboFmt;
        fboFmt.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
        fboFmt.setInternalTextureFormat(GL_RGBA8);
        g_state->fbo = std::make_unique<QOpenGLFramebufferObject>(renderWidth, renderHeight, fboFmt);
        QQuickRenderTarget rt = QQuickRenderTarget::fromOpenGLTexture(
            g_state->fbo->texture(),
            QSize(renderWidth, renderHeight)
        );
        rt.setDevicePixelRatio(kLifeRenderScale);
        rt.setMirrorVertically(true);
        g_state->quickWindow->setRenderTarget(rt);
        g_state->frameWidth = renderWidth;
        g_state->frameHeight = renderHeight;
    }

    auto* funcs = g_state->glContext->functions();
    auto* extra = g_state->glContext->extraFunctions();
    bool receivedPixels = false;
    auto const byteCount = static_cast<size_t>(g_state->frameWidth) * g_state->frameHeight * 4;
    g_state->rgbaBuffer.resize(byteCount);

    if (g_state->asyncReadback && g_state->readbackBytes != byteCount) {
        for (auto& slot : g_state->readbackSlots) {
            if (slot.fence) extra->glDeleteSync(slot.fence);
            slot.fence = nullptr;
            slot.pending = false;
            extra->glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
            extra->glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(byteCount), nullptr, GL_STREAM_READ);
        }
        extra->glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        g_state->readbackBytes = byteCount;
    }

    if (g_state->asyncReadback) {
        for (auto& slot : g_state->readbackSlots) {
            if (!slot.pending || !slot.fence) continue;
            auto const status = extra->glClientWaitSync(slot.fence, 0, 0);
            if (status == GL_WAIT_FAILED) {
                extra->glDeleteSync(slot.fence);
                slot.fence = nullptr;
                slot.pending = false;
                continue;
            }
            if (status != GL_ALREADY_SIGNALED && status != GL_CONDITION_SATISFIED) continue;
            extra->glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
            auto* pixels = static_cast<uint8_t*>(extra->glMapBufferRange(
                GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(byteCount), GL_MAP_READ_BIT
            ));
            if (pixels) {
                std::memcpy(g_state->rgbaBuffer.data(), pixels, byteCount);
                extra->glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
                receivedPixels = true;
            }
            extra->glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            extra->glDeleteSync(slot.fence);
            slot.fence = nullptr;
            slot.pending = false;
            break;
        }
    }

    if (shouldRenderScene) {
        g_state->renderControl->polishItems();
        g_state->renderControl->beginFrame();
        g_state->renderControl->sync();
        // Clear all pixels to transparent before Qt draws. This keeps the
        // full-resolution overlay clean at every aspect ratio and resize.
        g_state->fbo->bind();
        funcs->glClearColor(0.f, 0.f, 0.f, 0.f);
        funcs->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        g_state->fbo->release();
        g_state->renderControl->render();
        g_state->renderControl->endFrame();

        funcs->glPixelStorei(GL_PACK_ALIGNMENT, 4);
        if (g_state->asyncReadback) {
            auto& slot = g_state->readbackSlots[g_state->nextReadbackSlot];
            if (!slot.pending) {
                g_state->fbo->bind();
                extra->glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
                funcs->glReadPixels(0, 0, g_state->frameWidth, g_state->frameHeight,
                                    GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                slot.fence = extra->glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
                slot.pending = slot.fence != nullptr;
                extra->glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
                if (!slot.pending) {
                    // If the driver cannot create a fence, deliver this frame
                    // synchronously instead of silently dropping the update.
                    funcs->glReadPixels(0, 0, g_state->frameWidth, g_state->frameHeight,
                                        GL_RGBA, GL_UNSIGNED_BYTE, g_state->rgbaBuffer.data());
                    receivedPixels = true;
                }
                g_state->fbo->release();
                g_state->nextReadbackSlot = (g_state->nextReadbackSlot + 1) % g_state->readbackSlots.size();
            }
        } else {
            g_state->fbo->bind();
            funcs->glReadPixels(0, 0, g_state->frameWidth, g_state->frameHeight,
                                GL_RGBA, GL_UNSIGNED_BYTE, g_state->rgbaBuffer.data());
            g_state->fbo->release();
            receivedPixels = true;
        }
        g_state->renderDirty = false;
    }
    g_state->glContext->doneCurrent();

    if (receivedPixels) {
        outFrame->rgba = g_state->rgbaBuffer.data();
        outFrame->width = g_state->frameWidth;
        outFrame->height = g_state->frameHeight;
        outFrame->dirty = true;
    }
    return true;
}

extern "C" __declspec(dllexport) void life_core_send_mouse_move(float x, float y, int buttons, int mods) {
    if (!g_state || !g_state->quickWindow) return;
    QPointF pos(x, y);
    QMouseEvent ev(QEvent::MouseMove, pos, pos, Qt::NoButton, toQtButtons(buttons), toQtMods(mods));
    QCoreApplication::sendEvent(g_state->quickWindow.get(), &ev);
}

extern "C" __declspec(dllexport) void life_core_send_mouse_button(float x, float y, int button, bool down, int buttons, int mods) {
    if (!g_state || !g_state->quickWindow) return;
    QPointF pos(x, y);
    QMouseEvent ev(
        down ? QEvent::MouseButtonPress : QEvent::MouseButtonRelease,
        pos, pos, toQtButton(button), toQtButtons(buttons), toQtMods(mods)
    );
    QCoreApplication::sendEvent(g_state->quickWindow.get(), &ev);
    g_state->renderDirty = true;
}

extern "C" __declspec(dllexport) void life_core_send_wheel(float x, float y, float deltaX, float deltaY, int mods) {
    if (!g_state || !g_state->quickWindow) return;
    QPointF pos(x, y);
    if (deltaY != 0.0f && g_state->rootItem) {
        if (QQuickItem* flick = findScrollableFlickableAt(g_state->rootItem, pos)) {
            double curY = flick->property("contentY").toDouble();
            double maxY = std::max(0.0, flick->property("contentHeight").toDouble() - flick->height());
            double baseY = (g_state->scrollAnimating && g_state->scrollTargetItem == flick) ? g_state->scrollTargetY : curY;
            g_state->scrollTargetItem = flick;
            g_state->scrollTargetY = std::clamp(baseY - static_cast<double>(deltaY) * 105.0, 0.0, maxY);
            g_state->scrollAnimating = true;
            g_state->scrollTimer.restart();
            g_state->renderDirty = true;
            return;
        }
    }
    QPoint angle(static_cast<int>(deltaX * 120.0f), static_cast<int>(deltaY * 120.0f));
    QWheelEvent ev(pos, pos, QPoint(0, 0), angle, Qt::NoButton, toQtMods(mods), Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(g_state->quickWindow.get(), &ev);
    g_state->renderDirty = true;
}

extern "C" __declspec(dllexport) bool life_core_is_text_input_focused();

extern "C" __declspec(dllexport) void life_core_send_key(int qtKey, bool down, int mods, const wchar_t* text) {
    if (!g_state || !g_state->quickWindow) return;
    QString qtxt = (text && *text) ? QString::fromWCharArray(text) : QString();
    QKeyEvent ev(
        down ? QEvent::KeyPress : QEvent::KeyRelease,
        qtKey,
        toQtMods(mods),
        qtxt
    );
    ev.setAccepted(false);
    QCoreApplication::sendEvent(g_state->quickWindow.get(), &ev);
    if (down && g_state->backend && g_state->backend->panelVisible()) {
        bool escape = qtKey == Qt::Key_Escape;
        bool closeKey = qtKey == Qt::Key_X && !life_core_is_text_input_focused();
        if (escape || closeKey) {
            // Run the same no-argument hard-close path regardless of which QML
            // item had focus; synthetic Qt key events are not reliably routed
            // through every focus scope in the embedded render window.
            if (!g_state->rootItem || !QMetaObject::invokeMethod(
                    g_state->rootItem, "closeDashboardAnimated", Qt::DirectConnection)) {
                emit g_state->backend->closeRequested();
            }
        }
    }
    g_state->renderDirty = true;
}

extern "C" __declspec(dllexport) float life_core_get_blur_intensity() {
    if (!g_state || !g_state->backend) return 0.0f;
    return static_cast<float>(g_state->backend->blurIntensity());
}

extern "C" __declspec(dllexport) bool life_core_is_text_input_focused() {
    if (!g_state || !g_state->quickWindow) return false;
    QQuickItem* focusItem = g_state->quickWindow->activeFocusItem();
    if (!focusItem) return false;
    return focusItem->flags().testFlag(QQuickItem::ItemAcceptsInputMethod) &&
        QString::fromLatin1(focusItem->metaObject()->className()).contains("TextInput");
}
