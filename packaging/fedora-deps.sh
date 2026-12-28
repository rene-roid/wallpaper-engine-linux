#!/bin/bash
# What install.sh needs on Fedora. mpv's headers are in RPM Fusion.
set -e
dnf install -y "https://mirrors.rpmfusion.org/free/fedora/rpmfusion-free-release-$(rpm -E %fedora).noarch.rpm"
dnf install -y git cmake ninja-build clang lld extra-cmake-modules plasma-workspace plasma5support qt6-qtbase-private-devel \
    cmake\({VulkanHeaders,VulkanLoader,Plasma,PlasmaActivities}\) \
    cmake\(KF6{CoreAddons,Package,Config,Notifications,Crash,GlobalAccel,XmlGui,I18n}\) \
    cmake\(Qt6{Core,DBus,Network,Gui,Quick,QuickControls2,Qml,WebChannel,WebEngineCore,WebEngineQuick,LinguistTools}\) \
    pkgconfig\({liblz4,mpv,freetype2,fontconfig,libpulse,gl,egl,gbm}\)
