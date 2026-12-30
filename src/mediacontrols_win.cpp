#include "mediacontrols.h"
#include "player.h"

#include <QTimer>
#include <QUrl>
#include <QWindow>

#include <windows.h>

#include <systemmediatransportcontrolsinterop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.Streams.h>

namespace media = winrt::Windows::Media;

class SmtcControls : public MediaControls {
    Q_OBJECT
public:
    SmtcControls(Player *player, QWindow *window, QObject *parent)
        : MediaControls(parent)
        , m_player(player)
    {
        try {
            const auto interop = winrt::get_activation_factory<media::SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
            winrt::check_hresult(interop->GetForWindow(reinterpret_cast<HWND>(window->winId()),
                                                       winrt::guid_of<media::ISystemMediaTransportControls>(), winrt::put_abi(m_controls)));
            m_controls.IsEnabled(true);
            m_controls.IsPlayEnabled(true);
            m_controls.IsPauseEnabled(true);
            m_controls.IsNextEnabled(true);
            m_controls.IsPreviousEnabled(true);
            // Both events arrive on a system thread.
            m_pressed = m_controls.ButtonPressed([this](const auto &, const media::SystemMediaTransportControlsButtonPressedEventArgs &args) {
                const auto button = args.Button();
                QMetaObject::invokeMethod(this, [this, button] { press(button); }, Qt::QueuedConnection);
            });
            m_moved = m_controls.PlaybackPositionChangeRequested([this](const auto &, const media::PlaybackPositionChangeRequestedEventArgs &args) {
                const double seconds = std::chrono::duration<double>(args.RequestedPlaybackPosition()).count();
                QMetaObject::invokeMethod(this, [this, seconds] { m_player->seek(seconds); }, Qt::QueuedConnection);
            });
        } catch (const winrt::hresult_error &error) {
            qWarning("System media controls are not available: 0x%08x", unsigned(error.code()));
            m_controls = nullptr;
            return;
        }
        connect(player, &Player::songChanged, this, &SmtcControls::updateSong);
        connect(player, &Player::stateChanged, this, &SmtcControls::updateState);
        connect(player, &Player::seeked, this, &SmtcControls::updateTimeline);
        m_timer.setInterval(5000);
        connect(&m_timer, &QTimer::timeout, this, &SmtcControls::updateTimeline);
        updateSong();
        updateState();
    }

    // The handlers run on a system thread and point here.
    ~SmtcControls() override
    {
        if (!m_controls)
            return;
        try {
            m_controls.ButtonPressed(m_pressed);
            m_controls.PlaybackPositionChangeRequested(m_moved);
        } catch (const winrt::hresult_error &) {
        }
    }

private:
    void press(media::SystemMediaTransportControlsButton button)
    {
        using Button = media::SystemMediaTransportControlsButton;
        switch (button) {
        case Button::Play: m_player->play(); break;
        case Button::Pause: m_player->pause(); break;
        case Button::Next: m_player->next(); break;
        case Button::Previous: m_player->previous(); break;
        default: break;
        }
    }

    // The system may refuse any of these calls (after Explorer restarts, for one); the music goes on.
    void failed(const winrt::hresult_error &error)
    {
        if (!m_warned)
            qWarning("System media controls failed: 0x%08x", unsigned(error.code()));
        m_warned = true;
    }

    static winrt::hstring text(const QString &value) { return winrt::hstring(value.toStdWString()); }

    void updateSong()
    {
        try {
            const auto updater = m_controls.DisplayUpdater();
            updater.ClearAll();
            if (m_player->hasSong()) {
                updater.Type(media::MediaPlaybackType::Music);
                updater.MusicProperties().Title(text(m_player->title()));
                updater.MusicProperties().Artist(text(m_player->artist()));
                // Uri throws for anything it cannot parse.
                if (const QUrl cover(m_player->artwork()); cover.isValid() && cover.scheme() == QLatin1String("https")) {
                    updater.Thumbnail(winrt::Windows::Storage::Streams::RandomAccessStreamReference::CreateFromUri(
                        winrt::Windows::Foundation::Uri(text(cover.toString(QUrl::FullyEncoded)))));
                }
            }
            updater.Update();
            updateTimeline();
        } catch (const winrt::hresult_error &error) {
            failed(error);
        }
    }

    void updateState()
    {
        try {
            // Windows moves the position by itself between updates; no song, no work.
            const bool playing = m_player->hasSong() && !m_player->isPaused();
            if (playing != m_timer.isActive())
                playing ? m_timer.start() : m_timer.stop();
            using Status = media::MediaPlaybackStatus;
            m_controls.PlaybackStatus(!m_player->hasSong() ? Status::Closed : m_player->isPaused() ? Status::Paused : Status::Playing);
        } catch (const winrt::hresult_error &error) {
            failed(error);
        }
    }

    void updateTimeline()
    {
        try {
            const auto span = [](double seconds) { return std::chrono::duration_cast<winrt::Windows::Foundation::TimeSpan>(std::chrono::duration<double>(seconds)); };
            media::SystemMediaTransportControlsTimelineProperties timeline;
            timeline.StartTime(span(0));
            timeline.MinSeekTime(span(0));
            timeline.Position(span(m_player->position()));
            timeline.MaxSeekTime(span(m_player->duration()));
            timeline.EndTime(span(m_player->duration()));
            m_controls.UpdateTimelineProperties(timeline);
        } catch (const winrt::hresult_error &error) {
            failed(error);
        }
    }

    Player *m_player;
    QTimer m_timer;
    bool m_warned = false;
    winrt::event_token m_pressed{};
    winrt::event_token m_moved{};
    media::SystemMediaTransportControls m_controls{nullptr};
};

MediaControls *MediaControls::create(App *, Player *player, QWindow *window, QObject *parent) { return new SmtcControls(player, window, parent); }

#include "mediacontrols_win.moc"
