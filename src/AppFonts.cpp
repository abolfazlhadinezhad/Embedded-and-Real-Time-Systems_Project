#include "AppFonts.h"

#include <QApplication>
#include <QFontDatabase>
#include <QStringList>

namespace phase1 {
namespace {

QString loadFamily(const QString& path)
{
    const int fontId = QFontDatabase::addApplicationFont(path);
    if (fontId < 0) {
        return {};
    }

    return QFontDatabase::applicationFontFamilies(fontId).value(0);
}

QFont makeFont(const QString& family, QFont::Weight weight)
{
    return QFont(family, 10, weight);
}

} // namespace

std::optional<AppFonts> configurePersianUi(QApplication& app)
{
    const auto regularFamily = loadFamily(QStringLiteral(":/fonts/IRANSansX-Regular.ttf"));
    const auto mediumFamily = loadFamily(QStringLiteral(":/fonts/IRANSansX-Medium.ttf"));
    const auto boldFamily = loadFamily(QStringLiteral(":/fonts/IRANSansX-Bold.ttf"));
    if (regularFamily.isEmpty() || mediumFamily.isEmpty() || boldFamily.isEmpty()) {
        return std::nullopt;
    }

    app.setFont(makeFont(regularFamily, QFont::Normal));
    app.setLayoutDirection(Qt::RightToLeft);
    return AppFonts{makeFont(mediumFamily, QFont::Medium), makeFont(boldFamily, QFont::Bold)};
}

} // namespace phase1
