# Changelog

## 0.0.2

Lighter:
- The YouTube page loads on the first Play instead of at launch, and is dropped after ten minutes of pause. The track, position and queue come back.
- The hidden page no longer downloads covers and fonts, asks for the smallest video, and runs no service worker.
- An idle window no longer sometimes repaints at the full frame rate (a Qt animation timer that stayed on).
- Memory of covers that are no longer shown goes back to the system; after some browsing the app held a few hundred megabytes of it.
- Covers are decoded off the interface thread; downloads of covers that scrolled away are cancelled.

Fixed:
- Signing in: Google refuses it inside other apps, so it now happens in your own browser, in a separate empty profile that closes by itself.
- The session is kept across restarts.
- Artist and album links in the player bar, and the album in the system media controls.
- Pausing while a playlist opens left the old track under the new title.
- The repeat mode could be lost after a page load, or saved wrong when set from the system media controls.
- Next, the queue and seeking work before the page is loaded.
- Moving songs in an own playlist quickly, or at the end of a partly loaded one, could put them in the wrong place.
- A failed save, subscription or like is taken back in the interface.
- Recent searches are shown in the search field; "Remove like" is in the menu of a liked song.
- Closing the window without a system tray quits instead of hiding the window for good.
- Opening the window from the tray or the media controls closes the mini player.
- Links to searches with a plus sign, such as "C++".
- An odd cover address could stop the app on Windows.
- The window size is remembered when the app quits from the tray.

## 0.0.1

First release: Linux and Windows, with an Arch package, a Windows installer and a ZIP.
