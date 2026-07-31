# Build Instructions for KFind with Ignore Functionality

## Prerequisites

You need the following installed on your system:
- CMake (3.16 or later)
- Qt6 development packages
- KDE Frameworks 6 development packages
- C++ compiler (GCC or Clang)
- Git

### Ubuntu/Debian:
```bash
sudo apt update
sudo apt install build-essential cmake extra-cmake-modules qt6-base-dev \
    qt6-tools-dev kio-dev kconfig-dev kcoreaddons-dev ki18n-dev \
    kwidgetsaddons-dev kxmlgui-dev kcrash-dev karchive-dev \
    kfilemetadata-dev libkf6kio-dev
```

### Fedora:
```bash
sudo dnf install cmake extra-cmake-modules qt6-qtbase-devel \
    kf6-kio-devel kf6-kconfig-devel kf6-kcoreaddons-devel \
    kf6-ki18n-devel kf6-kwidgetsaddons-devel kf6-kxmlgui-devel \
    kf6-kcrash-devel kf6-karchive-devel kf6-kfilemetadata-devel
```

## Step-by-Step Build Process

### Step 1: Navigate to the Source Directory
```bash
cd /workspace/kfind_with_ignore
```

### Step 2: Create a Build Directory
```bash
mkdir build
cd build
```

### Step 3: Configure with CMake
```bash
cmake .. -DCMAKE_INSTALL_PREFIX=$HOME/.local
```

**Note:** Using `$HOME/.local` as install prefix avoids needing sudo privileges.

### Step 4: Build the Application
```bash
cmake --build . -j$(nproc)
```

The `-j$(nproc)` flag uses all available CPU cores for faster compilation.

### Step 5: Install the Application
```bash
cmake --install .
```

This installs:
- The `kfind` executable to `$HOME/.local/bin`
- Desktop file to `$HOME/.local/share/applications`
- Appdata file to `$HOME/.local/share/metainfo`

### Step 6: Update Desktop Database
```bash
update-desktop-database ~/.local/share/applications
```

### Step 7: Add to PATH (if needed)
If `$HOME/.local/bin` is not in your PATH, add it:
```bash
echo 'export PATH="$HOME/.local/bin:$PATH"' >> ~/.bashrc
source ~/.bashrc
```

## Running the Application

### Method 1: From Command Line
```bash
kfind
```

### Method 2: From Application Menu
After installation, "KFind" should appear in your desktop environment's application menu under "Utilities" or "System Tools".

## Testing the Ignore Functionality

### 1. Test Context Menu "Ignore..."
1. Run KFind and perform a search that returns multiple results
2. Right-click on any single result
3. Select "Ignore..." from the context menu
4. Choose a path from the submenu (e.g., "Downloads/inetpub/webcontent/admin/cache/")
5. The selected items should be removed from the results

### 2. Test "Ignore List..." Button
1. Click the "Ignore List..." button (below "Save As...")
2. The dialog should show all current ignore patterns
3. Click "Add..." to add a new pattern (e.g., `*.log`)
4. Click "Edit..." to modify an existing pattern
5. Click "Remove" to delete a pattern
6. Click "OK" to save changes

### 3. Test Pattern Persistence
1. Add some patterns via the "Ignore List..." dialog
2. Close KFind
3. Reopen KFind
4. Open "Ignore List..." dialog - patterns should still be there
5. Check the file: `~/.config/kfind/ignored`

### 4. Test Wildcard Patterns
Try these patterns in the "Ignore List..." dialog:
- `**/cache/` - Ignores any "cache" directory at any depth
- `*.tmp` - Ignores all .tmp files
- `**/temp/*.log` - Ignores .log files in any temp directory
- `node_modules/` - Ignores node_modules directories

### 5. Test Search Filtering
1. Add some ignore patterns
2. Perform a new search
3. Files/directories matching the patterns should not appear in results

## Troubleshooting

### Build Errors

**Error: "Qt6 not found"**
```bash
# Install Qt6 development packages
sudo apt install qt6-base-dev qt6-tools-dev
```

**Error: "KF6 not found"**
```bash
# Install KDE Frameworks 6 development packages
sudo apt install kf6-kio-dev kf6-kconfig-dev kf6-kcoreaddons-devel
```

**Error: "CMake version too old"**
```bash
# Install newer CMake
sudo apt install cmake
# Or download from https://cmake.org/download/
```

### Runtime Errors

**Error: "kfind: command not found"**
```bash
# Check if installed
ls -la ~/.local/bin/kfind

# Add to PATH
export PATH="$HOME/.local/bin:$PATH"
```

**Error: "Shared library not found"**
```bash
# Update library cache
sudo ldconfig

# Or set LD_LIBRARY_PATH
export LD_LIBRARY_PATH=$HOME/.local/lib:$LD_LIBRARY_PATH
```

### Debug Mode

To build with debug symbols:
```bash
cd build
cmake .. -DCMAKE_BUILD_TYPE=Debug
cmake --build . -j$(nproc)
```

To run with debug output:
```bash
QT_LOGGING_RULES="org.kde.kfind.debug=true" kfind
```

## Uninstalling

To remove the installed files:
```bash
cd build
sudo xargs rm < install_manifest.txt
```

Or manually remove:
```bash
rm ~/.local/bin/kfind
rm ~/.local/share/applications/org.kde.kfind.desktop
rm ~/.local/share/metainfo/org.kde.kfind.appdata.xml
```

## Development Notes

### File Structure
```
kfind_with_ignore/
├── src/
│   ├── ignorelist.h          # NEW: Ignore list manager header
│   ├── ignorelist.cpp        # NEW: Ignore list manager implementation
│   ├── kfinddlg.h            # MODIFIED: Added ignore list button and slot
│   ├── kfinddlg.cpp          # MODIFIED: Added ignore list dialog
│   ├── kfindtreeview.h       # MODIFIED: Added ignore context menu slots
│   ├── kfindtreeview.cpp     # MODIFIED: Added ignore context menu
│   ├── kquery.h              # (unchanged)
│   ├── kquery.cpp            # MODIFIED: Added ignore filtering
│   ├── kftabdlg.h            # (unchanged)
│   ├── kftabdlg.cpp          # (unchanged)
│   ├── main.cpp              # (unchanged)
│   └── CMakeLists.txt        # MODIFIED: Added new source files
├── build/                    # Created during build
└── CHANGES_SUMMARY.md        # Detailed change documentation
```

### Configuration File
Ignore patterns are stored in:
```
~/.config/kfind/ignored
```

Example content:
```
# KFind ignore patterns
# One pattern per line, supports gitignore-style wildcards:
#   **  - matches any directories recursively
#   *   - matches any characters except /
#   ?   - matches single character
# Examples:
#   **/cache/     - ignore any cache directory
#   *.asp         - ignore all .asp files
#   **/cache/*.asp - ignore .asp files in cache directories
#

**/cache/
*.tmp
node_modules/
```

## Contributing

If you want to contribute improvements:
1. Make your changes in the source files
2. Rebuild: `cd build && cmake --build . -j$(nproc)`
3. Reinstall: `cmake --install .`
4. Test thoroughly
5. Document your changes

## Support

For issues or questions:
- Check the CHANGES_SUMMARY.md for detailed implementation notes
- Review the source code comments in ignorelist.h/cpp
- Test with different pattern combinations
- Check ~/.config/kfind/ignored for saved patterns