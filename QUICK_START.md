# Quick Start Guide - KFind with Ignore Functionality

## Quick Build (5 minutes)

```bash
# 1. Go to source directory
cd /workspace/kfind_with_ignore

# 2. Create build directory
mkdir -p build && cd build

# 3. Configure
cmake .. -DCMAKE_INSTALL_PREFIX=$HOME/.local

# 4. Build
cmake --build . -j$(nproc)

# 5. Install
cmake --install .

# 6. Run
kfind
```

## Quick Test

### Test 1: Ignore via Context Menu
1. Run `kfind`
2. Search for files (e.g., search in your home directory)
3. Right-click on a result
4. Select "Ignore..." -> Choose a path
5. Items should disappear from results

### Test 2: Manage Ignore List
1. Click "Ignore List..." button
2. Add pattern: `*.log`
3. Click OK
4. Perform new search - .log files should be hidden

### Test 3: Check Persistence
```bash
cat ~/.config/kfind/ignored
```

## Common Patterns

| Pattern | Description |
|---------|-------------|
| `**/cache/` | Any cache directory at any depth |
| `*.tmp` | All .tmp files |
| `**/node_modules/` | Any node_modules directory |
| `*.log` | All log files |
| `temp/` | temp directory in search root |
| `**/*.bak` | All .bak files anywhere |

## Key Files

| File | Purpose |
|------|---------|
| `~/.config/kfind/ignored` | Saved ignore patterns |
| `src/ignorelist.cpp` | Pattern matching logic |
| `src/kfindtreeview.cpp` | Context menu implementation |
| `src/kfinddlg.cpp` | Ignore list dialog |

## Troubleshooting

**Command not found?**
```bash
export PATH="$HOME/.local/bin:$PATH"
```

**Build fails?**
```bash
sudo apt install build-essential cmake extra-cmake-modules \
    qt6-base-dev kf6-kio-dev kf6-kconfig-dev
```

**Patterns not working?**
- Check `~/.config/kfind/ignored` exists
- Ensure patterns don't have extra spaces
- Try simpler patterns first (e.g., `*.tmp`)

## Next Steps

- Read BUILD_INSTRUCTIONS.md for detailed setup
- Review CHANGES_SUMMARY.md for implementation details
- Test with various wildcard patterns
- Customize ignore patterns for your workflow