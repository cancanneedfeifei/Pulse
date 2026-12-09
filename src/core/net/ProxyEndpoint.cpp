#include "core/net/ProxyEndpoint.h"

#include <QStringList>

namespace pulse::core {

namespace {

/// 从 "http=127.0.0.1:7897" 这类条目里取等号右侧；没有等号则返回原串。
QString valueOf(const QString &item)
{
    const int eq = item.indexOf(QLatin1Char('='));
    return eq >= 0 ? item.mid(eq + 1).trimmed() : item.trimmed();
}

} // namespace

bool parseProxyEndpoint(const QString &raw, QString *host, quint16 *port)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) {
        return false;
    }

    // 优先级：https > http > 任意一段（socks 等），保证优先探测本机实际会用到的代理。
    QString httpsEntry;
    QString httpEntry;
    QString anyEntry;
    const QStringList parts = trimmed.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString candidate = valueOf(part);
        if (candidate.isEmpty()) {
            continue;
        }
        const QString lower = part.toLower();
        if (lower.startsWith(QLatin1String("https="))) {
            if (httpsEntry.isEmpty()) {
                httpsEntry = candidate;
            }
        } else if (lower.startsWith(QLatin1String("http="))) {
            if (httpEntry.isEmpty()) {
                httpEntry = candidate;
            }
        } else if (anyEntry.isEmpty()) {
            anyEntry = candidate;
        }
    }

    const QString chosen =
        !httpsEntry.isEmpty() ? httpsEntry : (!httpEntry.isEmpty() ? httpEntry : anyEntry);
    if (chosen.isEmpty()) {
        return false;
    }

    int colon = chosen.lastIndexOf(QLatin1Char(':'));
    // IPv6: "[::1]:7897" —— 端口分隔符在 ']' 之后。
    if (chosen.startsWith(QLatin1Char('['))) {
        const int bracket = chosen.indexOf(QLatin1Char(']'));
        if (bracket < 0) {
            return false;
        }
        colon = chosen.lastIndexOf(QLatin1Char(':'));
        if (colon < bracket) {
            return false;
        }
    }
    if (colon <= 0 || colon >= chosen.size() - 1) {
        return false;
    }

    QString parsedHost = chosen.left(colon).trimmed();
    const QString portText = chosen.mid(colon + 1).trimmed();
    if (parsedHost.startsWith(QLatin1Char('[')) && parsedHost.endsWith(QLatin1Char(']'))) {
        parsedHost = parsedHost.mid(1, parsedHost.size() - 2);
    }

    bool ok = false;
    const uint parsedPort = portText.toUInt(&ok);
    if (!ok || parsedPort == 0 || parsedPort > 65535 || parsedHost.isEmpty()) {
        return false;
    }

    if (host != nullptr) {
        *host = parsedHost;
    }
    if (port != nullptr) {
        *port = static_cast<quint16>(parsedPort);
    }
    return true;
}

} // namespace pulse::core
