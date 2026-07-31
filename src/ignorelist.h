/*
    ignorelist.h
    Manage ignore patterns for KFind search results
    
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef IGNORELIST_H
#define IGNORELIST_H

#include <QString>
#include <QStringList>
#include <QUrl>

/**
 * @class IgnoreList
 * @brief Manages a list of ignore patterns for filtering search results.
 * 
 * This class handles loading, saving, and matching ignore patterns.
 * Patterns are stored in ~/.config/kfind/ignored and support gitignore-style
 * wildcards including:
 * - ** for recursive directory matching
 * - * for any characters except /
 * - ? for single character
 * 
 * Examples:
 * - ** /cache/ matches any cache directory at any depth
 * - *.asp matches any .asp file
 * - ** /cache/ *.asp matches .asp files in any cache directory
 */
class IgnoreList
{
public:
    /**
     * Get the singleton instance of IgnoreList.
     */
    static IgnoreList* instance();
    
    /**
     * Load ignore patterns from the config file.
     * Called automatically on first use.
     */
    void load();
    
    /**
     * Save ignore patterns to the config file.
     */
    void save();
    
    /**
     * Add a pattern to the ignore list.
     * @param pattern The pattern to add (e.g., "** /cache/", "*.asp")
     */
    void addPattern(const QString &pattern);
    
    /**
     * Remove a pattern from the ignore list.
     * @param pattern The pattern to remove
     * @return true if pattern was found and removed
     */
    bool removePattern(const QString &pattern);
    
    /**
     * Get all ignore patterns.
     * @return List of all patterns
     */
    QStringList patterns() const;
    
    /**
     * Set all ignore patterns (replaces existing).
     * @param patterns The new list of patterns
     */
    void setPatterns(const QStringList &patterns);
    
    /**
     * Check if a URL matches any ignore pattern.
     * @param url The URL to check
     * @return true if the URL should be ignored
     */
    bool matches(const QUrl &url) const;
    
    /**
     * Check if a path matches any ignore pattern.
     * @param path The local file path to check
     * @return true if the path should be ignored
     */
    bool matchesPath(const QString &path) const;
    
    /**
     * Generate a list of path hierarchy options for ignore selection.
     * E.g., for "/home/user/Downloads/cache/file.txt" returns:
     * - home/user/Downloads/cache/file.txt
     * - home/user/Downloads/cache
     * - home/user/Downloads
     * - home/user
     * - home
     * @param path The full path to generate hierarchy from
     * @return List of paths from most specific to least
     */
    QStringList generatePathHierarchy(const QString &path) const;
    
    /**
     * Get the path to the ignore config file.
     * @return Full path to ~/.config/kfind/ignored
     */
    QString configFilePath() const;

    /**
     * Check if a single pattern matches a path, without touching the
     * persisted pattern list. Used for one-off matching (e.g. the
     * session-only "Hide" action) that mirrors Ignore's pattern syntax
     * but should never be saved to disk.
     * @param pattern The gitignore-style pattern to test
     * @param path The local file path to check
     */
    static bool patternMatches(const QString &pattern, const QString &path);

private:
    IgnoreList();
    ~IgnoreList() = default;

    // Prevent copying
    IgnoreList(const IgnoreList&) = delete;
    IgnoreList& operator=(const IgnoreList&) = delete;

    /**
     * Convert a gitignore-style pattern to a regular expression.
     */
    static QString patternToRegex(const QString &pattern);

    QStringList m_patterns;
    QString m_configPath;
    bool m_loaded;
};

#endif // IGNORELIST_H