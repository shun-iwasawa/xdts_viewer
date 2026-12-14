#include "pathutils.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QCoreApplication>

#ifdef __MACOS__
#include <QDirIterator>
#include <QTemporaryDir>

namespace {
// Resources shipped inside the app bundle. They are read-only, as changing the
// bundle would break its code signature.
// アプリバンドルに同梱するリソース。バンドルを変更するとコード署名が壊れるため、
// 読み取り専用として扱う。
QString bundledResourceDirPath() {
  return QDir::cleanPath(QCoreApplication::applicationDirPath() +
                         "/../Resources/xdts_viewer_resources");
}
}  // namespace
#endif

namespace PathUtils {
QString configDirPath() {
  return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
}

QString getUserSettingsPath() {
#ifdef __MACOS__
  return configDirPath() + "/xdts_viewer_user_settings.ini";
#endif
#ifndef __MACOS__
  return configDirPath() + "/usersettings.ini";
#endif
}

// The folder of the resources which users can customize (templates, default
// config and images).
// ユーザーがカスタマイズできるリソース（テンプレート、デフォルト設定、画像）の
// フォルダ。
QString getResourceDirPath() {
#ifdef __MACOS__
  // ~/Library/Application Support/XDTS Viewer/xdts_viewer_resources
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
         "/xdts_viewer_resources";
#else
  return QCoreApplication::applicationDirPath() + "/xdts_viewer_resources";
#endif
}

QString getPresetDirPath() { return getResourceDirPath() + "/xsheettemplates"; }

QString getDefaultFormatSettingsPath() {
  return getResourceDirPath() + "/defaultconfig.ini";
}

QString getProjectRoot() {
  return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

// Licenses and translations belong to the app. On macOS they are read from the
// bundle so that they are updated together with the app.
// ライセンスと翻訳はアプリの一部。macOSではアプリと一緒に更新されるように、
// バンドル内から読み込む。
QString getLicenseFolderPath() {
#ifdef __MACOS__
  return bundledResourceDirPath() + "/LICENSE";
#else
  return getResourceDirPath() + "/LICENSE";
#endif
}

QString getTranslationFolderPath() {
#ifdef __MACOS__
  return bundledResourceDirPath() + "/loc";
#else
  return getResourceDirPath() + "/loc";
#endif
}

#ifdef __MACOS__
// An existing user folder is never modified, so that customizations are kept.
// Deleting the folder restores the initial resources on the next launch.
// カスタマイズを保つため、既存のユーザー側フォルダは変更しない。フォルダを削除
// すると、次回起動時に初期状態に戻る。
void setupUserResources() {
  QString userDirPath = getResourceDirPath();
  QDir bundledDir(bundledResourceDirPath());
  if (QFileInfo::exists(userDirPath) || !bundledDir.exists()) return;

  // Copy into a temporary folder and rename it at the end, so that an
  // incomplete copy is never used.
  // 不完全なコピーが使われないように、一時フォルダへコピーしてから最後に
  // リネームする。
  QDir().mkpath(QFileInfo(userDirPath).path());
  QTemporaryDir tmpDir(userDirPath + "-XXXXXX");
  if (!tmpDir.isValid()) return;

  QDirIterator it(bundledDir.path(), QDir::Files, QDirIterator::Subdirectories);
  while (it.hasNext()) {
    QString srcPath      = it.next();
    QString relativePath = bundledDir.relativeFilePath(srcPath);
    if (relativePath.startsWith("loc/") || relativePath.startsWith("LICENSE/"))
      continue;
    QString dstPath = tmpDir.filePath(relativePath);
    if (!QDir().mkpath(QFileInfo(dstPath).path()) ||
        !QFile::copy(srcPath, dstPath))
      return;
  }

  if (QDir().rename(tmpDir.path(), userDirPath)) tmpDir.setAutoRemove(false);
}
#endif

// Always a pure string normalization (no OS round-trip via
// QFileInfo::canonicalFilePath()), so two processes calling this for the
// same path get identical results regardless of timing or whether the file
// exists yet in either process (this matters for InstanceManager, where the
// mothership and a worker process each canonicalize the same path
// independently). Folds case on Windows (NTFS is case-insensitive).
// QFileInfo::canonicalFilePath()によるOSへの問い合わせは行わない、純粋な文字列
// 正規化のみを行う。これにより、別々のプロセスが同じパスに対してこの関数を
// 呼んでも、タイミングやファイルの存在有無に関わらず同一の結果が得られる
// （InstanceManagerで母艦とワーカーが同じパスをそれぞれ独立に正規化する際に
// 重要）。Windows では大文字小文字を無視する（NTFSは大文字小文字を区別し
// ないため）。
QString canonicalizePath(const QString& path) {
  if (path.isEmpty()) return QString();

  QString canonical = QDir::cleanPath(QFileInfo(path).absoluteFilePath());

#ifndef __MACOS__
  canonical = canonical.toLower();
#endif

  return canonical;
}
}  // namespace PathUtils
