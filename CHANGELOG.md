# Changelog

## Unreleased

- The Plasma widget has a button that copies the link to the current song, to share it.
- Windows: a click on the tray icon opens a small player beside it, with the queue and a search for songs, as the
  Plasma widget has. The arrow in it opens the window.
- Fixed: the widget could show "play" while a song was playing, if Plasma had started after it.
- Fixed: a request to sign in from the mini player opened in the hidden window.

## 0.0.7

- The Plasma widget searches for songs: the magnifier opens the search, a click or Enter plays a song. All other
  results open in the window of the app. With nothing playing the widget shows the search at once.
- The queue changes at once when a song is picked, with placeholders until the rest of it is known. The old queue used
  to stay for a few seconds.
- Fixed: the artist and the position of the song before were shown under the title of a picked one until it started.
- Fixed: the cover in the panel and in the widget went blank for a moment when the song changed.
- Fixed: after a pick of an unavailable song, Play brings the previous song and its queue back.
- The current row of the widget's queue is easier to read in a light theme with a dark accent.

## 0.0.6

- Themes: a button beside the account opens them. Default takes the colour of the cover as before, System takes the
  colours of the desktop, eight more stay the same whatever plays, Custom takes an accent and a background of your
  choice, a colour or a picture. The picture can be dimmed or lightened, and the text turns dark on a light background,
  or as you set it. The Plasma widget can use the theme too. This replaces "Use artwork colours" in Settings.
- All settings apply at once, the language and the tray icon too; some took effect only after a restart.
- Fixed: a song stayed in the open list of liked music after its like was removed.

## 0.0.5

- The browser window closes right after the sign-in; it used to stay on YouTube Music for up to ten seconds. The app
  shows that it is loading meanwhile.

## 0.0.4

- Plasma widget with the current song, controls, ratings and the queue.
- Fixed: Play did nothing after a pause.
- Fixed: a like or dislike was not shown when the song was chosen again. Both are now shown in the lists too, and the
  thumbs are outlined until the song is rated.
- A click anywhere on the player bar opens the song, a click on the cover pauses it, and the side panel opens over the
  open player.
- Faster wheel scrolling, and volume steps in proportion to the wheel.
- The tray icon can follow the system theme, or be chosen in Settings.
- The app restarts itself after a change of language or tray icon, also when the desktop runs it as a service.

## 0.0.3

Fixed:
- The sign-in was lost after quitting and starting the app again.

## 0.0.2

Added:
- Packages for Debian (deb) and Fedora (rpm).
- Signing in through your own browser. Google refuses it inside other apps, so it happens in a small browser window with a separate empty profile, which closes by itself. The session is kept across restarts.
- Recent searches in the search field, and "Remove like" in the menu of a liked song.

Lighter:
- The YouTube page loads on the first Play instead of at launch, and is dropped after ten minutes of pause. The track, position and queue come back.
- The hidden page no longer downloads covers and fonts, asks for the smallest video, and runs no service worker.
- Memory of covers that are no longer shown goes back to the system; after some browsing the app held a few hundred megabytes of it.
- An idle window no longer sometimes repaints at the full frame rate (a Qt animation timer that stayed on).
- Covers are decoded off the interface thread; downloads of covers that scrolled away are cancelled.
- The lyrics and related panels stop asking for data while the player page is closed.

Fixed:
- Pausing while a song was still loading did not hold: it started playing anyway.
- Pausing while a playlist opens left the old track under the new title; picking something else during that wait could freeze the controls.
- Clicking two songs quickly, or an advertisement before the first song, could end in "Playback didn't start".
- The position shown during an advertisement was the advertisement's.
- The repeat mode could be lost after a page load, or saved wrong when set from the system media controls.
- Next, the queue and seeking work before the page is loaded.
- Two songs added to the queue at once could land in the wrong order.
- After a failed pick, Play brings back the song that is shown, not the one that failed.
- Only the first page of your playlists was loaded into the sidebar and "Add to playlist".
- A like on one row could show on another song after the list changed; a like made while another song was loading was dropped.
- A failed save, subscription or unlike is taken back in the interface, also when it came from a menu.
- Moving songs in an own playlist quickly, or at the end of a partly loaded one, could put them in the wrong place.
- Renaming a playlist whose privacy was unknown made it private.
- Refreshing History or the Library jumped to the top.
- Signing in again after the session ended, with another account, kept the first account's data.
- One refused request no longer signs you out; two in a row do.
- Space and Enter work on the button that has the keyboard focus.
- Artist and album links in the player bar, and the album in the system media controls.
- Closing the window without a system tray quits instead of hiding the window for good; a start in the tray without one shows the window.
- Opening the window from the tray or the media controls closes the mini player.
- Links to searches with a plus sign, such as "C++".
- On Windows, a failing call to the system media controls, or an odd cover address, could stop the app.
- The window size is remembered when the app quits from the tray.

## 0.0.1

First release: Linux and Windows, with an Arch package, a Windows installer and a ZIP.
