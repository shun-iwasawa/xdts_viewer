#pragma once
#ifndef PATHUTILS_H
#define PATHUTILS_H

#include <QString>

namespace PathUtils {
QString configDirPath();
QString getUserSettingsPath();
QString getPresetDirPath();
QString getDefaultFormatSettingsPath();
QString getResourceDirPath();
QString getProjectRoot();
QString getLicenseFolderPath();
QString getTranslationFolderPath();

#ifdef __MACOS__
// Copies the customizable resources from the app bundle to the user folder when
// the folder does not exist yet.
// ユーザー側フォルダがまだない場合に、ユーザーがカスタマイズするリソースを
// アプリバンドルからコピーする。
void setupUserResources();
#endif

// Normalizes a path for cross-process "is this file already open"
// comparisons (used by InstanceManager).
// 別プロセス間で「同じファイルが既に開いているか」を比較するためにパスを正規化する。
QString canonicalizePath(const QString& path);
}  // namespace PathUtils
#endif