# WebKit

The WebKit that shows web pages in [Cuarzo](https://github.com/CuarzoSoftware/Cuarzo): it's what `AKWebView` uses, the web view
of [Kay](https://github.com/CuarzoSoftware/Kay) (its optional `cz-kay-webview` library), and with it
[Voyager](https://github.com/CuarzoSoftware/Voyager).

It's the release 2.54.6 of [WPE WebKit](https://wpewebkit.org), WebKit's port for apps that draw pages themselves, without
GTK or Qt. This repo exists for these reasons:

- **Drag and drop.** WPE only drags things inside the page. The changes here let the app carry the drag (with its image, to other
  windows and apps) and drop on the page what comes from them: the `start-drag` and `drag-operation-changed` signals and the
  `webkit_web_view_drag_*` functions. Kay's web view needs them, so it can't be built with a distribution's WPE WebKit.
- **Pages under translucent toolbars.** `webkit_web_view_set_obscured_content_insets` tells the page which edges of the view are
  covered, as Safari does with its toolbar: it's laid out in what's left, and still drawn below them.
- **Pinching.** WPE doesn't handle a touchpad's pinches. `webkit_web_view_pinch_update` and `webkit_web_view_pinch_end` zoom the page
  around the pointer as Chrome does, unless the page uses the pinch itself, as maps do. Pages aren't told that they're smaller, scrolled or
  on another screen (only their visual viewport is), so what's fixed to the window stays in its place.
- **Notifications and shared screens.** Notifications can also come from service workers and with their site's origin, and the desktop is told when a page stops sharing the screen.
- **Push notifications.** WPE has no push service. The app can be it here: `WebKitNetworkSession::push-request` tells it what sites ask
  (`WebKitPushRequest`), and `webkit_network_session_deliver_push_message` gives them their messages, starting their service worker.
- **Video calls.** WPE's calls work between two pages, but not with the servers of most services. The changes here make them work with
  [Jitsi](https://jitsi.org), let shared screens and TURN servers be used, show and send the right colors, and send smaller or paused video
  when the page asks for it. Calls with many participants get valid offers, and cameras are found from inside the sandbox. Answers that leave out the connection data of the sections they reject, as Google Meet's do, are accepted; a camera added to a call that began without it is sent, and the videos of others play even if the page creates them out of view. Shared screens are captured at the frame rate and size that the page asks for. Local addresses are only given to pages allowed to use the camera or the microphone.
- **A fixed version**, with only the options Cuarzo uses.

What's added to WebKit's sources:

| Path | |
|------|-|
| `cuarzo/build.sh` | Builds WebKit in a container and installs it in `install/` |
| `cuarzo/Containerfile` | The container: Fedora 42 with the build dependencies |
| `cuarzo/patches/` | The changes to WebKit. **Already applied** to `Source/`: they're kept to apply them to newer releases |
| `meson.build` | Lets Cuarzo use what's in `install/`. It doesn't build WebKit |

## Building

Only `podman` is needed, as the build dependencies are installed in the container:

```bash
$ sudo dnf install podman   # Fedora
$ sudo apt install podman   # Debian, Ubuntu
$ sudo pacman -S podman     # Arch Linux

$ cuarzo/build.sh           # JOBS=8 cuarzo/build.sh for fewer jobs
```

It takes about an hour, and each job may need 2 GB of memory. WebKit runs from `install/`, which has absolute paths: run the script again
after moving the repo. To use it, see [Cuarzo's build instructions](https://github.com/CuarzoSoftware/Cuarzo/blob/main/BUILD.md#webkit-for-mail-and-voyager).

> ⚠️ What the container builds uses Fedora 42's libraries. Other distributions may have other versions of some of them (ICU,
> libjxl, libavif...), and then it doesn't start: build it there [without the container](#without-the-container).

To run it on Fedora 42:

```bash
$ sudo dnf install \
    glib2 libsoup3 libicu harfbuzz harfbuzz-icu freetype fontconfig libjpeg-turbo libpng libwebp \
    libavif libjxl lcms2 zlib-ng-compat expat libxml2 libxslt sqlite-libs libepoxy libdrm \
    mesa-libgbm mesa-libEGL libxkbcommon libgcrypt libtasn1 libseccomp systemd-libs enchant2 \
    hyphen atk at-spi2-atk libmanette libatomic gstreamer1 gstreamer1-plugins-base \
    gstreamer1-plugins-good gstreamer1-plugins-bad-free gstreamer1-plugin-libav bubblewrap \
    xdg-dbus-proxy openssl-libs pipewire-gstreamer
```

`pipewire-gstreamer` is to share the screen in video calls. The rest works without it.

## Without the container

Install the packages of your distribution, and run the `cmake` and `ninja` commands of [cuarzo/build.sh](cuarzo/build.sh) with the same options.
Cuarzo also expects libsoup's headers, library and `.pc` file in `install/`, as the end of the script does.

[librice](https://github.com/ystreet/librice) (0.4.3) is needed too, for video calls. Few distributions have it: build it with `cargo-c`
as [cuarzo/Containerfile](cuarzo/Containerfile) does, or build without calls (`-DENABLE_WEB_RTC=OFF`). WebKit can use libnice instead,
but not with its sandbox: pages' processes have no network in it, and librice makes the connections from the network process.

`bubblewrap` and `xdg-dbus-proxy` are for the sandbox pages run in. They're also needed to run it.

### Fedora

```bash
# To build it
$ sudo dnf install \
    clang lld cmake ninja-build python3 ruby rubygem-json perl-interpreter perl-FindBin \
    perl-English perl-File-Copy perl-JSON-PP gperf unifdef gettext pkgconf-pkg-config \
    glib2-devel harfbuzz-devel libicu-devel libjpeg-turbo-devel libepoxy-devel libgcrypt-devel \
    libsoup3-devel libtasn1-devel libtasn1-tools libxkbcommon-devel libxml2-devel libxslt-devel \
    libpng-devel sqlite-devel libwebp-devel zlib-ng-compat-devel freetype-devel fontconfig-devel \
    libavif-devel libjxl-devel lcms2-devel enchant2-devel hyphen-devel expat-devel libdrm-devel \
    mesa-libgbm-devel mesa-libEGL-devel systemd-devel libseccomp-devel at-spi2-core-devel \
    at-spi2-atk-devel libmanette-devel libatomic wayland-devel libinput-devel gstreamer1-devel \
    gstreamer1-plugins-base-devel gstreamer1-plugins-bad-free-devel openssl-devel bubblewrap xdg-dbus-proxy

# To play video and audio, and for video calls
$ sudo dnf install \
    gstreamer1-plugins-good gstreamer1-plugins-bad-free gstreamer1-plugin-libav \
    pipewire-gstreamer
```

### Debian 13, Ubuntu 26.04

```bash
# To build it
$ sudo apt install \
    clang lld cmake ninja-build python3 ruby perl gperf unifdef gettext pkgconf libglib2.0-dev \
    libharfbuzz-dev libicu-dev libjpeg-dev libepoxy-dev libgcrypt20-dev libsoup-3.0-dev \
    libtasn1-6-dev libtasn1-bin libxkbcommon-dev libxml2-dev libxslt1-dev libpng-dev \
    libsqlite3-dev libwebp-dev zlib1g-dev libfreetype-dev libfontconfig-dev libavif-dev \
    libjxl-dev liblcms2-dev libenchant-2-dev libhyphen-dev libexpat1-dev libdrm-dev libgbm-dev \
    libegl-dev libgles-dev libsystemd-dev libseccomp-dev libatspi2.0-dev libatk1.0-dev \
    libatk-bridge2.0-dev libmanette-0.2-dev libwayland-dev libinput-dev libgstreamer1.0-dev \
    libgstreamer-plugins-base1.0-dev libgstreamer-plugins-bad1.0-dev libssl-dev bubblewrap \
    xdg-dbus-proxy

# To play video and audio, and for video calls
$ sudo apt install \
    gstreamer1.0-plugins-good gstreamer1.0-plugins-bad gstreamer1.0-libav gstreamer1.0-gl \
    gstreamer1.0-pipewire
```

### Arch Linux

```bash
# To build it
$ sudo pacman -S --needed \
    clang lld cmake ninja python ruby ruby-stdlib perl gperf unifdef gettext pkgconf glib2-devel \
    harfbuzz-icu icu libjpeg-turbo libepoxy libgcrypt libsoup3 libtasn1 libxkbcommon libxml2 \
    libxslt libpng sqlite libwebp zlib freetype2 fontconfig libavif libjxl lcms2 enchant hyphen \
    expat libdrm mesa systemd-libs libseccomp at-spi2-core libmanette wayland libinput gstreamer \
    gst-plugins-base gst-plugins-bad-libs openssl bubblewrap xdg-dbus-proxy

# To play video and audio, and for video calls
$ sudo pacman -S --needed \
    gst-plugins-good gst-plugins-bad gst-libav gst-plugin-pipewire
```

## License

WebKit's own: GNU LGPL 2.1 and BSD, depending on the file (see [Source/WebCore/LICENSE-LGPL-2.1](Source/WebCore/LICENSE-LGPL-2.1)
and [Source/WebCore/LICENSE-APPLE](Source/WebCore/LICENSE-APPLE)). The changes in `cuarzo/patches` are under the license of the files they modify.
