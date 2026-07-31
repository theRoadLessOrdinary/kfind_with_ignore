/*
    ignorelist.cpp
    Manage ignore patterns for KFind search results
    
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "ignorelist.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>

IgnoreList* IgnoreList::instance()
{
    static IgnoreList* s_instance = nullptr;
    if (!s_instance) {
        s_instance = new IgnoreList();
    }
    return s_instance;
}

IgnoreList::IgnoreList()
    : m_loaded(false)
{
    // Set up config path: ~/.config/kfind/ignored
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    m_configPath = configDir + QStringLiteral("/kfind/ignored");
}

void IgnoreList::load()
{
    if (m_loaded) {
        return;
    }
    
    m_patterns.clear();
    
    QFile file(m_configPath);
    if (!file.exists()) {
        m_loaded = true;
        return;
    }
    
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
        while (!in.atEnd()) {
            QString line = in.readLine().trimmed();
            // Skip empty lines and comments
            if (!line.isEmpty() && !line.startsWith(QLatin1Char('#'))) {
                m_patterns.append(line);
            }
        }
        file.close();
    }
    
    m_loaded = true;
}

void IgnoreList::save()
{
    // Ensure directory exists
    QFileInfo fileInfo(m_configPath);
    QDir dir = fileInfo.absoluteDir();
    if (!dir.exists()) {
        dir.mkpath(QStringLiteral("."));
    }
    
    QFile file(m_configPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);
        out << "# KFind ignore patterns\n";
        out << "# One pattern per line, supports gitignore-style wildcards:\n";
        out << "#   **  - matches any directories recursively\n";
        out << "#   *   - matches any characters except /\n";
        out << "#   ?   - matches single character\n";
        out << "# Examples:\n";
        out << "#   **/cache/     - ignore any cache directory\n";
        out << "#   *.asp         - ignore all .asp files\n";
        out << "#   **/cache/*.asp - ignore .asp files in cache directories\n";
        out << "#\n\n";
        
        for (const QString &pattern : std::as_const(m_patterns)) {
            out << pattern << '\n';
        }
        file.close();
    }
}

void IgnoreList::addPattern(const QString &pattern)
{
    load(); // Ensure patterns are loaded
    
    // Don't add duplicates
    if (!m_patterns.contains(pattern)) {
        m_patterns.append(pattern);
        save();
    }
}

bool IgnoreList::removePattern(const QString &pattern)
{
    load(); // Ensure patterns are loaded
    
    bool removed = m_patterns.removeAll(pattern) > 0;
    if (removed) {
        save();
    }
    return removed;
}

QStringList IgnoreList::patterns() const
{
    const_cast<IgnoreList*>(this)->load(); // Ensure loaded
    return m_patterns;
}

void IgnoreList::setPatterns(const QStringList &patterns)
{
    m_patterns = patterns;
    m_loaded = true;
    save();
}

QString IgnoreList::patternToRegex(const QString &pattern)
{
    QString regex = pattern;
    
    // Escape regex special characters except * and ?
    // We need to handle: . ^ $ + { } [ ] \ | ( )
    static const QRegularExpression specialChars(QStringLiteral(R"([.^$+{}[\]\\|()])"));
    
    QString result;
    result.reserve(regex.size() * 2);
    
    int i = 0;
    while (i < regex.size()) {
        QChar c = regex[i];
        
        if (c == QLatin1Char('*')) {
            // Check for **
            if (i + 1 < regex.size() && regex[i + 1] == QLatin1Char('*')) {
                // ** matches anything, including across directories
                result += QStringLiteral(".*");
                i += 2;
                // Skip trailing / if present after **
                if (i < regex.size() && regex[i] == QLatin1Char('/')) {
                    result += QStringLiteral("/?");
                    i++;
                }
            } else {
                // Single * matches anything except /
                result += QStringLiteral("[^/]*");
                i++;
            }
        } else if (c == QLatin1Char('?')) {
            // ? matches single character except /
            result += QStringLiteral("[^/]");
            i++;
        } else if (specialChars.match(c).hasMatch()) {
            // Escape regex special characters
            result += QLatin1Char('\\');
            result += c;
            i++;
        } else {
            result += c;
            i++;
        }
    }
    
    return result;
}

bool IgnoreList::matches(const QUrl &url) const
{
    if (!url.isLocalFile()) {
        return false;
    }
    return matchesPath(url.toLocalFile());
}

bool IgnoreList::matchesPath(const QString &path) const
{
    const_cast<IgnoreList*>(this)->load(); // Ensure loaded

    if (m_patterns.isEmpty()) {
        return false;
    }

    for (const QString &pattern : std::as_const(m_patterns)) {
        if (patternMatches(pattern, path)) {
            return true;
        }
    }

    return false;
}

bool IgnoreList::patternMatches(const QString &pattern, const QString &path)
{
    QString regexStr = patternToRegex(pattern);

    // Handle patterns that should match anywhere in path
    // vs patterns anchored to start/end
    QString fullRegex;

    if (pattern.endsWith(QLatin1Char('/'))) {
        // Directory pattern: regexStr already ends with its own literal
        // "/", which is what anchors it to match the directory itself and
        // everything under it. Appending another "(/|$)" here (as earlier
        // versions did) required a second "/" or end-of-string
        // immediately after that trailing slash, which never occurs for
        // any file inside the directory, so directory patterns (as
        // generated by the right-click Ignore/Hide submenus) never
        // actually matched anything.
        fullRegex = QStringLiteral("(^|/)") + regexStr;
    } else if (pattern.startsWith(QLatin1String("**")) || pattern.startsWith(QLatin1Char('*'))) {
        // Pattern can match starting anywhere, but must still end exactly
        // at a path-component boundary so e.g. "*.asp" doesn't also match
        // "*.aspx".
        fullRegex = regexStr + QStringLiteral("(?=/|$)");
    } else if (pattern.contains(QLatin1String("**")) || pattern.contains(QLatin1Char('*'))) {
        // Pattern with wildcards - allow matching at any directory level
        fullRegex = QStringLiteral("(^|/)") + regexStr + QStringLiteral("(?=/|$)");
    } else {
        // Simple pattern - match as substring or full path component
        fullRegex = QStringLiteral("(^|/)") + regexStr + QStringLiteral("(/|$)");
    }

    QRegularExpression regex(fullRegex);
    return regex.match(path).hasMatch();
}

QStringList IgnoreList::generatePathHierarchy(const QString &path) const
{
    QStringList hierarchy;
    
    // Normalize the path
    QString normalized = QDir::cleanPath(path);
    
    // Remove leading slash if present
    if (normalized.startsWith(QLatin1Char('/'))) {
        normalized = normalized.mid(1);
    }
    
    // Split into components
    QStringList parts = normalized.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    
    // Build hierarchy from full path down to root
    // E.g., "Downloads/inetpub/webcontent/admin/cache" ->
    //   Downloads/inetpub/webcontent/admin/cache
    //   Downloads/inetpub/webcontent/admin
    //   Downloads/inetpub/webcontent
    //   Downloads/inetpub
    //   Downloads
    
    while (!parts.isEmpty()) {
        hierarchy.append(parts.join(QLatin1Char('/')));
        parts.removeLast();
    }
    
    return hierarchy;
}

QString IgnoreList::configFilePath() const
{
    return m_configPath;
}