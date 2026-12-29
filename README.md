# ARSLANIUS On C++

ARSLANIUS On C++ is a portable console operating system ported from the original [ARSLANIUS](https://github.com/Armsoup/ARSLANIUS) to native C++17 (x64).

PLEASE SEND YOUR IDEAS on [Telegram](https://t.me/+8FQ20tOaKI5lNGMy) or [Discussions](https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/discussions)

> **What Windows NT was to Windows 9x — same interface, completely new kernel.**

Starting from the original batch version, the project evolves into a standalone `.exe` with its own console handling via WinAPI, user system, registry, background services, restore points, and application ecosystem.

The system runs directly from any folder and automatically initializes itself on first launch.

# [**DOWNLOAD LATEST STABLE**](https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/releases/latest)

# [**DOWNLOAD TESTING BUILD**](https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/releases/tag/C++OS-553)

> **Starting with version ARSLANIUS 29 RC2, the compilation and building of .exe and .cpp files are performed in the "VisualStudio 2022 Community" environment.**

* * *

Features

• Boot menu with Safe Mode, Diagnostic Mode and manual

• Boot animation (20-frame loading bar)

• User accounts: SYSTEM, SYSTEM ADMINISTRATOR, GUEST, and custom users

• Access control with 5 privilege levels

• sudo command with admin password verification

• Background services (SysPulse, NetMonitor, TrustedInstaller)

• Recovery Environment with 6 options

• Startup Repair — recreates kernel, registry, and BCD

• Restore Points and System Restore

• System Image Backup and Recovery

• SMSS - Session Manager Subsystem, each user creates a new thread

• LSASS - verifies password hashes, manages the SAM database (including integrity checks), and assigns privilege tokens and generates SIDs

• SERVICES and svchost - a thread for services

• Auto-updates - simply enter 'wu', and if updates are available, enter 'update-install'.

• Memory Diagnostic tool

• ARS Store (application installer - Scanner, NotePad Lite, Calc)

• OOBE (Out-Of-Box Experience) - first-time setup with Windows XP setup music

• Full event logging (system.log)

• 21 BSOD (Blue Screen of Death) types with stop codes

• Integrity protection - SHA-256, Antihack, file size limits, config structure validation on every boot

• Lockdown mode - blocks all logins until OOBE is completed

• Portable architecture using executable path detection

• x64 native - no 32-bit limitations

* * *
Build numbering logic

Build 383

Initially, the number 243 was taken as the approximate total count of compilations, 
but by the time ARSLANIUS 31 Beta 2 was released, the figure had reached 257.

# Emerald (Stable)

• ARSLANIUS 31 Release - build 383

No service packs

# Aurora (Latest Stable)

• ARSLANIUS 32 Release - build 486

No service packs

# Blackcomb (Testing)

• ARSLANIUS Beta 1 - build 515

• ARSLANIUS Beta 2 - build 534

• ARSLANIUS Beta 3 - build 553

* * *

# ARSLANIUS Driver SDK

The ARSLANIUS Driver SDK allows anyone to extend the ARSLANIUS operating system with custom drivers written in C++.

## Quick Start

### 1. Prerequisites

- Microsoft Visual Studio 2022 or later (with C++ workload)
- ARSLANIUS (build 383 or later)

### 2. Get the SDK

Copy these files to your project folder:

- `arslanius.h` - The SDK header

- `template.cpp` - Sample driver to use as a starting point

### 3. Build Your Driver

Open **x64 Native Tools Command Prompt for VS 2022** and run:

```bat
cl /LD your_driver.cpp /Fe:your_driver.asd /EHsc /MT
```

This creates your_driver.asd - a 64-bit DLL with all dependencies statically linked.

1. Copy your_driver.asd to the Drivers folder inside Settings And System Files
2. Restart ARSLANIUS
3. The driver will load automatically at boot
4. Verify Installation

After boot, your driver's commands will be available in the ARSLANIUS shell.

Type help to see all available commands (including driver commands).

---

Sample Driver: template.asd

The included template.cpp demonstrates all 27 API functions and provides 4 commands:

```cpp
// template.asd - ARSLANIUS Sample Driver (SDK v2.0)
// Demonstrates ALL API functions for driver developers.
//
// Build (x64 Native Tools Command Prompt for VS):
//   cl /LD template.cpp /Fe:template.asd /EHsc /MT
//
// Copy template.asd to the Drivers folder and restart ARSLANIUS.

#include <windows.h>
#include <iostream>
#include <string>
#include <sstream>
#include "arslanius.h"

using namespace std;

ARSLANIUS_API* api = nullptr;

// =====================================================================
// COMMAND: sdk.demo — Demonstrates all API functions
// =====================================================================
void cmd_sdk_demo(const string& args) {
    api->clear_screen();
    api->set_color("0e");
    api->print("============================================================\n");
    api->print("         ARSLANIUS DRIVER SDK DEMO\n");
    api->print("============================================================\n\n");
    
    // === SYSTEM INFO ===
    api->print("[ SYSTEM ]\n");
    api->print("  OS: "); api->print(api->get_os_name()); api->print("\n");
    api->print("  Build: "); api->print(api->get_build()); api->print("\n");
    api->print("  User: "); api->print(api->get_current_user()); api->print("\n");
    api->print("  Safe Mode: "); api->print(api->get_safe_mode() ? "YES" : "NO"); api->print("\n");
    api->print("  Root: "); api->print(api->get_root_path()); api->print("\n");
    api->print("\n");
    
    // === REGISTRY ===
    api->print("[ REGISTRY ]\n");
    const char* osName = api->read_registry("OS_NAME");
    api->print("  OS_NAME = "); api->print(osName); api->print("\n");
    
    api->write_registry("SDK_DEMO", "Hello from driver!");
    api->print("  [ OK ] Wrote SDK_DEMO to registry\n");
    
    const char* demoVal = api->read_registry("SDK_DEMO");
    api->print("  SDK_DEMO = "); api->print(demoVal); api->print("\n");
    
    api->delete_registry("SDK_DEMO");
    api->print("  [ OK ] Deleted SDK_DEMO\n");
    api->print("\n");
    
    // === FILES ===
    api->print("[ FILES ]\n");
    
	string TEMP;
	string path = (TEMP = string(api->get_config_path())) + "\\SAM";
    if (api->file_exists(path.c_str())) {
        api->print("  SAM: EXISTS\n");
    }
    
	const char* home = api->get_driver_home("ARSLANIUS_SDK");
	const char* file = "\\demo.txt";
	string pathFile = string(home) + file;
	
    api->write_file(pathFile.c_str(), "Created by ARSLANIUS SDK Demo.\n");
	string toprint = "  [ OK ] Wrote: " + pathFile + "\n";
    api->print(toprint.c_str());
    
    api->append_file(pathFile.c_str(), "This line was appended.\n");
    api->print("  [ OK ] Appended to demo.txt\n");
    
    const char* content = api->read_file(pathFile.c_str());
    api->print("  demo.txt content:\n");
    api->print(content);
    
    api->delete_file(pathFile.c_str());
    api->print("  [ OK ] Deleted demo.txt\n");
    
	string pathDel = "rmdir /s /q \"" + string(home) + "\"";
    api->shell_execute(pathDel.c_str());
    api->print("  [ OK ] Removed folder\n");
    api->print("\n");
    
    // === SECURITY ===
    api->print("[ SECURITY ]\n");
    
    const char* hash = api->calculate_hash("Acy98iolop_isArslanius-kop");
    api->print("  Hash of user 'SYSTEM': "); api->print(hash); api->print("\n");
    
    api->print("  User 'SYSTEM': ");
    api->print(api->user_exists("SYSTEM") ? "EXISTS" : "NOT FOUND");
    api->print("\n\n");
    
    // === OUTPUT ===
    api->print("[ OUTPUT ]\n");
    api->print("  print() - normal output\n");
    api->print_slow("  print_slow() - typewriter effect\n", 50);
    api->print("\n");
    
    api->print("[ DONE ] SDK Demo complete!\n");
    api->write_log("SDK_DEMO_RUN");
    api->pause();
}

// =====================================================================
// COMMAND: sdk.calc — Interactive calculator
// =====================================================================
void cmd_sdk_calc(const string& args) {
    api->print("=== CALCULATOR ===\n");
    api->print("Enter expression (e.g., 5+7) or 'exit'\n\n");
    
    while (true) {
        api->print("calc> ");
        
        string input;
        getline(cin, input);
        
        if (input.empty()) continue;
        if (input == "exit" || input == "quit") break;
        
        int a, b;
        char op;
        stringstream ss(input);
        ss >> a >> op >> b;
        
        if (ss.fail()) {
            api->print("[ ERROR ] Use format: number+number\n");
            continue;
        }
        
        int result = 0;
        switch (op) {
            case '+': result = a + b; break;
            case '-': result = a - b; break;
            case '*': result = a * b; break;
            case '/': 
                if (b == 0) { api->print("Error: division by zero\n"); continue; }
                result = a / b; 
                break;
            default:
                api->print("Unknown operator. Use +, -, *, /\n");
                continue;
        }
        
        char buf[64];
        sprintf(buf, "%d %c %d = %d\n", a, op, b, result);
        api->print(buf);
    }
    
    api->print("Bye!\n");
}

// =====================================================================
// COMMAND: sdk.time — Current date and time
// =====================================================================
void cmd_sdk_time(const string& args) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    
    char buf[64];
    sprintf(buf, "Time: %02d:%02d:%02d\n", st.wHour, st.wMinute, st.wSecond);
    api->print(buf);
    
    sprintf(buf, "Date: %02d.%02d.%d\n", st.wDay, st.wMonth, st.wYear);
    api->print(buf);
}

// =====================================================================
// COMMAND: sdk.info — Driver information
// =====================================================================
void cmd_sdk_info(const string& args) {
    api->print("=== SDK Sample Driver ===\n");
    api->print("Version: 2.0.0\n");
    api->print("Author: ARSLANIUS Community\n");
    api->print("\nCommands provided:\n");
    api->print("  sdk.demo  - Full API demonstration\n");
    api->print("  sdk.calc  - Interactive calculator\n");
    api->print("  sdk.time  - Current date and time\n");
    api->print("  sdk.info  - This information\n");
}

// =====================================================================
// DRIVER ENTRY POINT
// =====================================================================
extern "C" __declspec(dllexport) int asd_init(ARSLANIUS_API* a) {
    api = a;
    
    api->register_command("sdk.demo", cmd_sdk_demo);
    api->register_command("sdk.calc", cmd_sdk_calc);
    api->register_command("sdk.time", cmd_sdk_time);
    api->register_command("sdk.info", cmd_sdk_info);
    
    api->print("[ DRIVER ] SDK Sample loaded. Commands: sdk.demo, sdk.calc, sdk.time, sdk.info\n");
    api->write_log("DRIVER_SDK_SAMPLE_LOADED");
    
    return BAROS_SUCCESS;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD r, LPVOID lp) { return TRUE; }
```

Command Description

sdk.demo Full API demonstration (registry, files, security, output)

sdk.calc Interactive calculator (+, -, *, /)

sdk.time Current date and time

sdk.info Driver information and available commands

To try it:

```bat
cl /LD template.cpp /Fe:template.asd /EHsc /MT
copy template.asd "C:\Path\To\ARSLANIUS\Settings And System Files\Drivers\"
```

Then restart ARSLANIUS and type sdk.demo.

---

### API Reference

Commands & Shell

```cpp
void register_command(const char* name, CommandHandler handler);
void unregister_command(const char* name);
void execute_command(const char* cmd);
```

### Console Output

```cpp
void print(const char* text);
void print_slow(const char* text, int delay);     // Typewriter effect
void clear_screen();
void set_color(const char* color);     // VGA hex: "0e", "1f", "4f", etc.
void pause();
```

Registry

```cpp
const char* read_registry(const char* key);
void write_registry(const char* key, const char* value);
void delete_registry(const char* key);
```

### File System

```cpp
bool file_exists(const char* path);
bool dir_exists(const char* path);
const char* read_file(const char* path);
void write_file(const char* path, const char* content);
void append_file(const char* path, const char* content);
bool delete_file(const char* path);
bool create_directory(const char* path);
```

### System

```cpp
void write_log(const char* message);
const char* get_current_user();
const char* get_os_name();
const char* get_build();
int get_safe_mode();
int shell_execute(const char* command);   // Runs external programs
const char* get_root_path();
const char* get_config_path();
const char* get_users_path();
const char* get_drivers_path();
const char* get_driver_home(const char* driver_name);
```

### Security

```cpp
const char* calculate_hash(const char* input);
bool user_exists(const char* username);
```

---

### Driver Structure

Every driver must export this function:

```cpp
extern "C" __declspec(dllexport) int asd_init(ARSLANIUS_API* api);
```

It receives the API table and returns 0 on success.

### Minimal driver example:

```cpp
#include <windows.h>
#include "arslanius.h"

ARSLANIUS_API* api = nullptr;

void my_command(const std::string& args) {
    api->print("Hello from my driver!\n");
}

extern "C" __declspec(dllexport) int asd_init(ARSLANIUS_API* a) {
    api = a;
    api->register_command("mycommand", my_command);
    api->print("[ DRIVER ] My driver loaded!\n");
    return 0;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD r, LPVOID lp) { return TRUE; }
```

---
### File Extensions

Extension Purpose

.asd ARSLANIUS Driver (compiled DLL)

.cpp Driver source code (C++)

arslanius.h SDK header file

---

### Troubleshooting

Driver not loading (0 loaded, 0 failed):

· Check that the .asd file is in the Drivers folder inside Settings And System Files

· Check that the file extension is .asd (not .dll or .asd.dll)

Driver fails to load (Error 193):

· The driver must be compiled as 64-bit (x64). Use x64 Native Tools Command Prompt.

· ARSLANIUS 28 RC and later are 64-bit applications.

Commands not working after loading:

· Ensure command names are lowercase and contain no spaces.

· Check that asd_init returned 0.

* * *

## ARSLAN-SCRIPT

Arslan-Script is a built-in scripting language for ARSLANIUS, 
inspired by the original 19th version of the batch project.

### Quick Start

  as-interpreter
  Enter filename: my_script.as

### Example
```text
var wh = 1
while wh = 1
    print "Hello! Enter your name: "
    input name
	print_f ""
    print "Hi, "
    print_f name
	pause
	end
endwhile
```

### Features

  - print / print_f - output
  - input / getch - input
  - var / calc - variables and math
  - if / #endif - conditionals
  - while / endwhile - loops
  - end - exit script
  - wakeupvar - keep variable in RAM longer
  - writefile/appendfile/readfile - filesystem
  - RAM with TTL (30 min) and garbage collector

---

### Drivers vs Scripts

| Feature | Drivers (.asd) | Scripts (.as)|
|--------|---------------|----------------|
| Access | Full (WinAPI, files, registry) | Sandboxed (fake_ram only) |
| On crash | BSoD 0x15 | try/catch, OS alive |
| Autoload | Yes | No |
| Can register commands | Yes | No |
| Entry level | C++, x64 compiler | 10 commands |

* * *
# General Features
## Hibernation and Fast Boot

ARSLANIUS supports full session hibernation:

- **hibernate** - saves current session to `hibernate.sys` and exits
- On next boot - prompts to resume
- Password is required to resume
- If user was deleted from SAM during hibernation → BSoD 0x18
### If "FAST_BOOT=1", the system automatically enters hibernation upon shutdown.

## Hotkeys

|  Key | Action |
|---|---|
| **Ctrl+Alt+K** | Kernel hot-reload. Re-reads BCD/REG, reloads all drivers, keeps session. |
| **Ctrl+Alt+Shift** | Secure Attention Sequence (like Ctrl+Alt+Del in Windows). Opens SecureAS lockmenu. |

## BSoD Reference

| Code | Name | Meaning |
|---|---|---|
| 0x1a | CONFIG_ROOT_NOT_FOUND | Settings folder missing |
| 0x1 | KERNEL_NOT_FOUND | SAM file missing |
| 0x2 | SYSTEM_ACCOUNT_HASH_MISMATCH | SYSTEM hash wrong |
| 0x3 | REGISTRY_VERSION_MISMATCH | REG_VERSION wrong |
| 0x4 | REGISTRY_NOT_FOUND | REG.cfg missing |
| 0x5 | RESERVED_USERNAME_DETECTED | BarOS AUTHORITY in SAM |
| 0x6 | CRITICAL_STRUCTURE_CORRUPTION | Debugger detected |
| 0x7 | BAD_SYSTEM_CONFIG_INFO | REG.cfg incomplete |
| 0x8 | KERNEL_INCOMPLETE | SYSTEM/ADMIN missing |
| 0x9 | LOGON_ATTACK_DETECTED | 10 failed logins |
| 0x10 | KERNEL_LOCKED | SAM > 12 KB |
| 0x11 | REGISTRY_LOCKED | REG.cfg > 2 KB |
| 0x12 | LOG_OVERFLOW | system.log > 150 KB |
| 0x13 | BCD_CORRUPTED | BCD incomplete |
| 0x14 | BCD_NOT_FOUND | BCD missing |
| 0x15 | DRIVER_CRITICAL_FAILURE | Driver returned BAROS_CRITICAL |
| 0x16 | CRITICAL_KERNEL_ERROR | General kernel error |
| 0x18 | RESUME_USER_NOT_FOUND | Hibernate user deleted |
| 0x19 | SAM_DOES_NOT_MATCH_CACHE | SAM does not match the cache |
| DIED | CRITICAL_PROCESS_DIED | Critical Process (ArsLogon, arsinit, SMSS or LSASS) "died" |
| UNKNOWN | UNKNOWN_ERROR | An unknown error occurred; please try checking the dump file located at \Settings And System Files\Minidump |
| 666 | MANUAL_CRASH | User typed `bsod` |

* * *

System Structure

ARSLANIUS/

├─ ARSLANIUS.exe

├─ Backup/

├─ Settings And System Files/

│⠀├─ SAM

│⠀├─ REG.cfg

│⠀├─ BCD

│⠀├─ system.log

│⠀├─ Drivers/

│⠀└─ systemprofile/

├─ Users/

├─ Programs/

└─ RestorePoints/

* * *

How to Run

1. Copy the ARSLANIUS folder to any location.

2. Launch ARSLANIUS.exe.

3. On first boot, complete OOBE (Out-Of-Box Experience) to create your user account.

4. Login as your user.

5. Type help for a list of commands.
