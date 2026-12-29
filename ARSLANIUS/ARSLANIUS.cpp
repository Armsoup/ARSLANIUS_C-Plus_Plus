// Copyright © Armsoup 2026
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#pragma warning(disable: 6258)
#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <thread>
#include <mmsystem.h>
#include <algorithm>
#include <cctype>
#include <conio.h>
#include <charconv>
#include <direct.h>
#include <io.h>
#include <filesystem>
#include <psapi.h>
#include <functional>
#include <mutex>
#include <stack>
#include <winternl.h>
#include <random>
#include "resource.h"
#include "miniz.h"
#include "arslanius.h"
#include "BuildVersion.h"
#include <winhttp.h>

std::map<std::string, CommandHandler> driverCommands;
ARSLANIUS_API g_api;

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "ntdll.lib")
#pragma comment(lib, "winhttp.lib")

typedef struct _PEB64 {
	BYTE Reserved1[2];
	BYTE BeingDebugged;
	BYTE Reserved2[1];
	BYTE Reserved3[2];
	DWORD Ldr;
	DWORD ProcessParameters;
	BYTE Reserved4[52];
	DWORD PostProcessInitRoutine;
	DWORD Reserved5[128];
	DWORD SessionId;
} PEB64, * PPEB64;

#define GetPeb() ((PPEB64)__readgsqword(0x60))

#define FLG_HEAP_ENABLE_TAIL_CHECK 0x10
#define FLG_HEAP_ENABLE_FREE_CHECK 0x20
#define FLG_HEAP_VALIDATE_PARAMETERS 0x40

#define UNKNOWN_ACTION 0x2000
#define ERROR_INIT 0x2001
#define SUCCESS_INIT 0x2002
#define SUCCESS_CHECK_PASSWORD 0x2501
#define ERROR_CHECK_PASSWORD 0x2502
#define USER_NOT_FOUND 0x2503
#define SUCCESS_SAM 0x2601
#define ERROR_SAM 0x2602
#define SUCCESS_CREATE_TOKEN 0x2701
#define ERROR_ACCESS_DENIED_TOKEN 0x2702

std::vector<void*> g_TrapPages;
std::atomic<bool> g_AntiHackRunning = true;
std::atomic<bool> isServicesRunning = false;
std::atomic<bool> g_samViolation = false;
std::atomic<bool> g_antiHackAlive = false;

using namespace std;
typedef NTSTATUS(NTAPI* NtReadVirtualMemory_t)(
	HANDLE ProcessHandle,
	PVOID BaseAddress,
	PVOID Buffer,
	SIZE_T NumberOfBytesToRead,
	PSIZE_T NumberOfBytesRead
	);

typedef NTSTATUS(NTAPI* RtlGetVersionPtr)(PRTL_OSVERSIONINFOW);

typedef NTSTATUS(NTAPI* NtQueryInformationProcess_t)(
	HANDLE ProcessHandle,
	PROCESSINFOCLASS ProcessInformationClass,
	PVOID ProcessInformation,
	ULONG ProcessInformationLength,
	PULONG ReturnLength
	);

NtQueryInformationProcess_t pNtQueryInformationProcess = nullptr;
NtReadVirtualMemory_t OriginalNtReadVirtualMemory = nullptr;

struct RAM_Cell {
	string value;
	chrono::steady_clock::time_point last_access;
};
map<string, RAM_Cell> fake_ram;
mutex ram_mutex;

[[noreturn]] void load_error(string_view code) {
	if (code == "17") {
		system("cls");
		system("color 0f");
		cout << "======================================================================================================================" << endl;
		cout << "                                                ARSLANIUS BOOT MANAGER" << endl;
		cout << "======================================================================================================================" << endl;
		cout << endl;
		cout << "ARSLANIUS failed to start. A recent hardware or software change might be" << endl;
		cout << "the cause." << endl;
		cout << endl;
		cout << "Status: 0xc00000017" << endl;
		cout << "Info: CRITICAL_RAM_OUTFIT" << endl;
		cout << endl;
		cout << "File: \\ARSLANIUS.exe" << endl;
		cout << endl;
		cout << "======================================================================================================================" << endl;
		system("pause");
		abort();
	}
	abort();
}

bool IsMemoryAvailable() {
	const SIZE_T TEST_SIZE = 15 * 1024 * 1024;
	void* testMem = VirtualAlloc(NULL, TEST_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (testMem == NULL) {
		return 0;
	}
	VirtualFree(testMem, 0, MEM_RELEASE);
	return 1;
}

struct MemoryGuard {
	MemoryGuard() {
		if (!IsMemoryAvailable()) load_error("17");
	}
};

MemoryGuard __memory_guard;

// =====================================================================
// CONSTANTS
// =====================================================================
const string REG_VERSION = "32.1";
const string OS_NAME_DEFAULT = "ARSLANIUS";
const string CODENAME_DEFAULT = "Blackcomb";
const string EXPECTED_SYSTEM_HASH = "57a98c0544492de7afb6aaa83cfa058c6b445e7c4c24127b13d2cfac748e1150";
const string_view EXPECTED_ADMIN_HASH = "8f84f2200431dc8458256e74fbd76a8030e4ac684855c599ba31714b7a8adc05";
const string_view EXPECTED_VERIFY_HASH = "dc5beab642b6740e4b141eb72a1ae60864761e439356ee6e4fb6c3eb6e35fd7a";
const int BOOT_TIMEOUT_DEFAULT = 30;
const int DEFAULT_MODE_DEFAULT = 1;
const int MAX_LOGIN_ATTEMPTS = 10;
const size_t MAX_KERNEL_SIZE = 12288;
const size_t MAX_REGISTRY_SIZE = 2048;
const size_t MAX_LOG_SIZE = 153600;

// =====================================================================
// GLOBAL VARIABLES
// =====================================================================
string VersionBarOSkrnl;
string rootPath;
string configRoot;
string SAMPath;
string usersRoot;
string programsRoot;
string sysProf;
string sysServices;
string HomeDefault;
string regPath;
string logPath;
string bcdPath;
string restoreRoot;
string currentUser;
string CurrentPath;
string userHome;
string osName = OS_NAME_DEFAULT;
string currentBuild = CURRENT_BUILD;
string codename = CODENAME_DEFAULT;
// string codename = "";
string REG_VERSION_FOUND = "0";
string lastStopCode;
string systemColor = "0e";
string adminColor = "4f";
string userColor = "1f";
string t_c;
string ConfigPath;
string ex_c;
string failFile;
string adminUser;
string color_user;
string defaultuserHome;
string Terminationservice;
string regKey = "SYSTEM_COLOR";
string legalnoticecaption;
string legalnoticetext;

DWORD64 bootTimeout = BOOT_TIMEOUT_DEFAULT;
DWORD64 logoutTimeout = 60;
DWORD64 kernelStartTime = 0;
DWORD64 savedUptime = 0;
DWORD64 fileSize = 0;
DWORD threadSMSSid;
DWORD oldSMSSid;
bool enableLua = 1;
bool fastBoot = 1;
bool setup = 0;
bool sudo_command = 0;
bool lockdown = 0;
bool requestFromResume = 0;
bool safeMode = 0;
bool rec = 0;
bool earlycons = 0;
bool DriverloadOFF = 0;
bool autorun = 1;
bool SuccessAuth = 0;
bool recoveryRequest = 0;
bool EnableAnonymousLogin = 1;
bool arslogonInitializated = 0;
bool dontdisplaylastusername = 0;
bool skip_execution = 0;
bool AntiHack_Active = 0;
bool allownanosyschange = 0;
atomic<bool> isTrustedInsActive = 0;
atomic<bool> isNetMonitorActive = 0;
atomic<bool> isSysPulseActive = 0;
atomic<bool> isARSUpdateActive = 0;
atomic<bool> isMemGuardActive = 0;
atomic<bool> isLSCActive = 0;
atomic<bool>* ServActive = nullptr;
int defaultMode = DEFAULT_MODE_DEFAULT;
int bootChoice = 0;
int diagnostic = 0;
int lastSuccessfulMode = 0;
int acpiRequest = 0;
int loginAttempts = 0;
int bootcount = 0;
int successfulboot = 0;
int cmdcalls = 0;

static string sam_cache;
static bool sam_loaded = false;
HANDLE hSession1 = NULL;
HANDLE hOriginalBuffer = NULL;
HANDLE hSasBuffer = NULL;
HANDLE hSession0Buffer = NULL;
HANDLE g_hAntiHackThread = NULL;

enum Key { UP = 1000, DOWN, LEFT, RIGHT, DEL, HOME, END };

enum PrivilegeType {
	PRIV_NONE = 0,
	PRIV_NETWORKSERVICE = 1,
	PRIV_LOCALSERVICE = 2,
	PRIV_GUEST = 3,
	PRIV_USER = 4,
	PRIV_ADMIN = 5,
	PRIV_SYSTEM = 6
};

struct token {
	string sid;
	PrivilegeType privilege = PRIV_NONE;
};

static token Token;

namespace fs = filesystem;

// =====================================================================
// FORWARD DECLARATIONS
// =====================================================================
string ParseDownloadUrl(const string& json, const string& assetName);
string GenerateSID(string_view user);
string formatDouble(double value);
string readFile(const string& path);
string trim(string_view s);
string calculateHash(string_view input);
string ParseTagName(string_view json);
string getCurrentDateTime();
string getUptime();
string getOSName();
string CheckForUpdates();
void BarOSkrnl(string_view Kernel_mode);
void SERVICES(const string& ServiceToStart);
void arsinit(string_view action);
void SMSS();
void pause();
void loadBCD();
void saveBCD();
void bootMenu();
void normalBoot();
void safeModeBoot();
void AutoRepair();
void INITSESSION0();
void WriteToSession0(const string& text);
void recoveryEnv();
void diagnosticMode(int mode);
void startupRepair();
void restoreMenu();
void imageRecovery();
void memoryDiag();
void ResumeRing3();
void logonScreen();
void check_all();
void applyColor();
void RunArsUpdateOnce();
void cmdLoop();
void print_slow(string_view text, int delay);
void check_AUTHORITY();
void check_kernel();
void check_registry();
void SaveBSODRunnerScore(int score);
void BSOD_Runner();
void check_BCD();
void installapp(string_view app_id);
void core(const string& cmd);
void bsod(string_view code);
void arslogon(string_view authority, const string& username, string_view password);
void shutdownScreen();
void interfaceScreen();
void writeLog(string_view message, string_view importance);
void writeFile(const string& path, string_view content);
void appendFile(const string& path, string_view content);
void setColor(string_view colorCode);
void SetConsoleWidthOnly(int newWidth);
void garbage_collector();
void executeLine(string_view line);
void runScript(const string& path);
bool IsNewerAvailable(string_view remoteTag, string_view localBuild);
bool DownloadFile(const string& url, const string& destPath);
bool checkHash(string_view input, string_view expectedHash);
bool fileExists(string_view path);
bool dirExists(string_view path);
bool isRestForGuest(string_view target);
bool isProtectedPath(const fs::path& target);
bool evaluateStringCondition(string_view expr);
bool isWindowsTerminal();
int getrand(int min, int max);
int ParseBuildNumber(string_view s);
double evaluateWithVars(string_view expr, size_t& pos);
DWORD LSASS(string_view action, string* out = nullptr, const string& user = "", string_view additional = "");
vector<string> split(const string& s, char delimiter);

// =====================================================================
// IMPLEMENTATION: UTILITY FUNCTIONS
// =====================================================================

bool IsSystem() {
	return Token.privilege == PRIV_SYSTEM;
}

bool IsAdmin() {
	return Token.privilege == PRIV_ADMIN;
}

bool IsUser() {
	return Token.privilege == PRIV_USER;
}

bool IsGuest() {
	return Token.privilege == PRIV_GUEST;
}

bool IsService() {
	if (Token.sid == "S-7-0-18" && Token.privilege == PRIV_SYSTEM) return 1;
	return Token.privilege == PRIV_LOCALSERVICE || Token.privilege == PRIV_NETWORKSERVICE;
}

string GetSID() {
	return Token.sid;
}

bool NotDefined() {
	bool a = !IsService() && !IsSystem() && !IsAdmin() && !IsUser() && !IsGuest();
	bool b = (Token.privilege == PRIV_NONE) || (trim(Token.sid) == "");
	return a || b;
}

string trim(string_view s) {
	size_t start = s.find_first_not_of(" \t\r\n");
	if (start == string::npos) return "";
	size_t end = s.find_last_not_of(" \t\r\n");
	return string(s.substr(start, end - start + 1));
}

int getrand(int min, int max) {
	static random_device rd;
	static mt19937 gen(rd());
	uniform_int_distribution<> dist(min, max);
	return dist(gen);
}

string getUptime() {
	if (kernelStartTime == 0) return "[ ERROR ] For some unknown reason, the kernel wasn't initialized.";
	DWORD64 now = GetTickCount64();
	DWORD64 elapsed = savedUptime + (now - kernelStartTime);
	DWORD64 seconds = elapsed / 1000;
	DWORD64 minutes = seconds / 60;
	DWORD64 hours = minutes / 60;
	DWORD64 days = hours / 24;
	DWORD64 years = days / 365;
	days %= 365;
	DWORD64 months = days / 30;
	days %= 30;
	seconds %= 60;
	minutes %= 60;
	hours %= 24;
	char buf[128];
	if (years > 0) {
		sprintf_s(buf, "%lluy %llum %llud %lluh %llum %llus", years, months, days, hours, minutes, seconds);
	}
	else if (months > 0) {
		sprintf_s(buf, "%llum %llud %lluh %llum %llus", months, days, hours, minutes, seconds);
	}
	else if (days > 0) {
		sprintf_s(buf, "%llud %lluh %llum %llus", days, hours, minutes, seconds);
	}
	else if (hours > 0) {
		sprintf_s(buf, "%lluh %llum %llus", hours, minutes, seconds);
	}
	else if (minutes > 0) {
		sprintf_s(buf, "%llum %llus", minutes, seconds);
	}
	else {
		sprintf_s(buf, "%llus", seconds);
	}
	return string(buf);
}

string getOSName() {
	string name;
	if (!codename.empty()) {
		name = osName + " " + codename;
	}
	else {
		name = osName;
	}
	return name;
}

vector<string> split(const string& s, char delimiter) {
	vector<string> tokens;
	string token;
	istringstream tokenStream(s);
	while (getline(tokenStream, token, delimiter)) {
		token = trim(token);
		if (!token.empty()) tokens.push_back(token);
	}
	return tokens;
}

bool fileExists(string_view path) {
	return fs::exists(path) && fs::is_regular_file(path);
}

bool dirExists(string_view path) {
	return fs::exists(path) && fs::is_directory(path);
}

string getCurrentDateTime() {
	auto now = chrono::system_clock::now();
	time_t tt = chrono::system_clock::to_time_t(now);
	struct tm tm_info;
	localtime_s(&tm_info, &tt);
	char buf[64];
	strftime(buf, sizeof(buf), "%d.%m.%Y %H:%M:%S", &tm_info);
	return string(buf);
}

void writeLog(string_view message, string_view importance) {
	static mutex log_mutex;
	lock_guard<mutex> lock(log_mutex);
	ofstream log(logPath, ios::app | ios::binary);
	if (log.is_open()) {
		log << "[" << getCurrentDateTime() << "] " << importance << ": " << message << '\n';
		log.flush();
		log.close();
	}
}

string readFile(const string& path) {
	ifstream f(path, ios::binary);
	if (!f.is_open()) return "";
	return string((istreambuf_iterator<char>(f)), istreambuf_iterator<char>());
}

void writeFile(const string& path, string_view content) {
	ofstream f(path, ios::binary);
	if (f.is_open()) {
		f.write(content.data(), content.size());
		f.close();
	}
}

void appendFile(const string& path, string_view content) {
	ofstream f(path, ios::app | ios::binary);
	if (f.is_open()) {
		f.write(content.data(), content.size());
		f.close();
	}
}

string formatDouble(double value) {
	ostringstream oss;
	oss.imbue(locale::classic());
	oss << value;
	return oss.str();
}

void garbage_collector() {
	while (true) {
		this_thread::sleep_for(chrono::minutes(30));
		auto now = chrono::steady_clock::now();

		lock_guard<mutex> lock(ram_mutex);
		for (auto it = fake_ram.begin(); it != fake_ram.end(); ) {
			auto duration = chrono::duration_cast<chrono::minutes>(now - it->second.last_access).count();
			if (duration >= 30) {
				it = fake_ram.erase(it);
			}
			else {
				++it;
			}
		}
	}
}

double evaluateWithVars(string_view expr, size_t& pos) {
	stack<double> values;
	stack<char> ops;

	auto applyOp = [&]() {
		if (values.size() < 2 || ops.empty()) {
			while (!ops.empty()) ops.pop();
			return;
		}
		double b = values.top(); values.pop();
		double a = values.top(); values.pop();
		char op = ops.top(); ops.pop();
		switch (op) {
		case '+': values.push(a + b); break;
		case '-': values.push(a - b); break;
		case '*': values.push(a * b); break;
		case '/': values.push(b != 0 ? a / b : 0.0); break;
		case '%': values.push(b != 0 ? (int)a % (int)b : 0); break;
		case '>': values.push(a > b ? 1.0 : 0.0); break;
		case '<': values.push(a < b ? 1.0 : 0.0); break;
		case '=': values.push(a == b ? 1.0 : 0.0); break;
		case '!': values.push(a != b ? 1.0 : 0.0); break;
		}
		};

	auto precedence = [](char op) {
		if (op == '>' || op == '<' || op == '=' || op == '!') return 1;
		if (op == '+' || op == '-') return 2;
		if (op == '*' || op == '/' || op == '%') return 3;
		return 0;
		};

	while (pos < expr.length()) {
		char c = expr[pos];

		if (isspace(c)) { pos++; continue; }

		if (isdigit(c) || c == '.') {
			string num;
			while (pos < expr.length() && (isdigit(expr[pos]) || expr[pos] == '.')) {
				num += expr[pos++];
			}
			try {
				values.push(stod(num));
			}
			catch (...) {
				cout << "ERROR: Invalid comparison" << endl;
			}
			continue;
		}

		if (isalpha(c) || c == '_') {
			string varName;
			while (pos < expr.length() && (isalnum(expr[pos]) || expr[pos] == '_')) {
				varName += expr[pos++];
			}

			double varValue = 0.0;
			bool is_found = false;

			{
				lock_guard<mutex> lock(ram_mutex);
				auto it = fake_ram.find(varName);
				if (it != fake_ram.end()) {
					is_found = true;
					it->second.last_access = chrono::steady_clock::now();
					try {
						varValue = stod(it->second.value);
					}
					catch (...) {
						varValue = 0.0;
					}
				}
			}

			if (is_found) {
				values.push(varValue);
			}
			else {
				cout << "[ ERROR ] Variable not found: " << varName << endl;
				values.push(0.0);
			}
			continue;
		}

		if (c == '(') {
			pos++;
			values.push(evaluateWithVars(expr, pos));
			if (pos < expr.length() && expr[pos] == ')') pos++;
			continue;
		}

		if (c == ')') {
			pos++;
			while (!ops.empty()) applyOp();
			return values.empty() ? 0.0 : values.top();
		}

		if (strchr("+-*/%><=!", c)) {
			while (!ops.empty() && precedence(ops.top()) >= precedence(c)) {
				applyOp();
			}
			ops.push(c);
			pos++;
			continue;
		}

		pos++;
	}

	while (!ops.empty()) applyOp();
	return values.empty() ? 0.0 : values.top();
}

bool evaluateStringCondition(string_view expr) {
	string clean_expr = trim(expr);

	char op = 0;
	size_t op_pos = string::npos;

	if ((op_pos = clean_expr.find('=')) != string::npos) op = '=';
	else if ((op_pos = clean_expr.find('!')) != string::npos) op = '!';
	else if ((op_pos = clean_expr.find('>')) != string::npos) op = '>';
	else if ((op_pos = clean_expr.find('<')) != string::npos) op = '<';

	if (op_pos == string::npos) {
		size_t pos = 0;
		return evaluateWithVars(clean_expr, pos) != 0.0;
	}

	string left = trim(clean_expr.substr(0, op_pos));
	string right = trim(clean_expr.substr(op_pos + 1));

	auto resolveValue = [](const string& part) -> string {
		if (part.size() >= 2 && part.front() == '"' && part.back() == '"') {
			return part.substr(1, part.size() - 2);
		}
		lock_guard<mutex> lock(ram_mutex);
		if (fake_ram.find(part) != fake_ram.end()) {
			fake_ram[part].last_access = chrono::steady_clock::now();
			return fake_ram[part].value;
		}
		return part;
		};

	string left_val = resolveValue(left);
	string right_val = resolveValue(right);
	try {
		size_t p1, p2;
		double num_left = stod(left_val, &p1);
		double num_right = stod(right_val, &p2);
		if (p1 == left_val.size() && p2 == right_val.size()) {
			switch (op) {
			case '=': return num_left == num_right;
			case '!': return num_left != num_right;
			case '>': return num_left > num_right;
			case '<': return num_left < num_right;
			}
		}
	}
	catch (...) {}

	switch (op) {
	case '=': return left_val == right_val;
	case '!': return left_val != right_val;
	case '>': return left_val > right_val;
	case '<': return left_val < right_val;
	}

	return false;
}

struct ScriptEnd {};
void executeLine(string_view line) {
	string trimmed = trim(line);

	size_t inline_comment = trimmed.find("//");
	if (inline_comment == string::npos) inline_comment = trimmed.find('#');
	if (inline_comment != string::npos) {
		trimmed = trim(trimmed.substr(0, inline_comment));
	}

	if (trimmed.empty()) return;

	size_t space_pos = trimmed.find(' ');
	string command = (space_pos == string::npos) ? trimmed : trimmed.substr(0, space_pos);
	string args = (space_pos == string::npos) ? "" : trim(trimmed.substr(space_pos + 1));

	if (command == "print") {
		string target = trim(args);

		if (target != "\"\\n\"" && !target.empty() && target.front() == '"' && target.back() == '"') {
			target = target.substr(1, target.length() - 2);
			cout << target;
			cout << flush;
		}
		else {
			lock_guard<mutex> lock(ram_mutex);
			if (target != "\"\\n\"" && fake_ram.find(target) != fake_ram.end()) {
				fake_ram[target].last_access = chrono::steady_clock::now();
				cout << fake_ram[target].value << flush;
			}
			else if (target == "\"\\n\"") {
				cout << "\n";
			}
		}
	}
	else if (command == "pause") {
		pause();
	}
	else if (command == "print_f") {
		string target = trim(args);

		if (target != "\"\\n\"" && !target.empty() && target.front() == '"' && target.back() == '"') {
			target = target.substr(1, target.length() - 2);
			cout << target << endl;
		}
		else {
			lock_guard<mutex> lock(ram_mutex);
			if (target != "\"\\n\"" && fake_ram.find(target) != fake_ram.end()) {
				fake_ram[target].last_access = chrono::steady_clock::now();
				cout << fake_ram[target].value << endl;
			}
			else if (target == "\"\\n\"") {
				cout << "\n";
			}
		}
	}
	else if (command == "input") {
		string expr = trim(args);
		string varName = expr;
		size_t eqPos = expr.find('=');
		if (eqPos != string::npos) {
			varName = trim(expr.substr(0, eqPos));
		}

		if (!varName.empty()) {
			string user_input;
			getline(cin, user_input);

			lock_guard<mutex> lock(ram_mutex);
			fake_ram[varName] = { user_input, chrono::steady_clock::now() };
		}
	}
	else if (command == "getch") {
		string expr = trim(args);
		string varName = expr;
		size_t eqPos = expr.find('=');
		if (eqPos != string::npos) {
			varName = trim(expr.substr(0, eqPos));
		}

		if (!varName.empty()) {
			char TEMP = _getch();

			lock_guard<mutex> lock(ram_mutex);
			fake_ram[varName] = { string(1, TEMP), chrono::steady_clock::now() };
		}
	}
	else if (command == "wakeupvar") { // This command is needed because the GC clears variables every 30 minutes; so, instead of writing 'print x', write 'wakeupvar x'.
		string target = trim(args);
		lock_guard<mutex> lock(ram_mutex);
		auto it = fake_ram.find(target);
		if (it == fake_ram.end()) {
			cout << "[ Arslan-Script ERROR ] Variable not found: " << target << endl;
		}
		else {
			it->second.last_access = chrono::steady_clock::now();
		}
	}
	else if (command == "getUser") {
		string target = trim(args);
		lock_guard<mutex> lock(ram_mutex);
		if (fake_ram.find(target) == fake_ram.end()) {
			cout << currentUser;
		}
		else {
			fake_ram[target] = { currentUser, chrono::steady_clock::now() };
		}
	}
	else if (command == "getBuild") {
		string target = trim(args);
		lock_guard<mutex> lock(ram_mutex);
		if (fake_ram.find(target) == fake_ram.end()) {
			cout << currentBuild;
		}
		else {
			fake_ram[target] = { currentBuild, chrono::steady_clock::now() };
		}
	}
	else if (command == "getOSName") {
		string target = trim(args);
		lock_guard<mutex> lock(ram_mutex);
		if (fake_ram.find(target) == fake_ram.end()) {
			cout << getOSName();
		}
		else {
			fake_ram[target] = { getOSName(), chrono::steady_clock::now() };
		}
	}
	else if (command == "calc") {
		try {
			string expr = args;
			size_t eqPos = expr.find('=');
			if (eqPos != string::npos) {
				string varName = trim(expr.substr(0, eqPos));
				string valueExpr = trim(expr.substr(eqPos + 1));

				size_t pos = 0;
				double result = evaluateWithVars(valueExpr, pos);

				lock_guard<mutex> lock(ram_mutex);
				fake_ram[varName] = { formatDouble(result), chrono::steady_clock::now() };
			}
			else {
				size_t pos = 0;
				evaluateWithVars(expr, pos);
			}
		}
		catch (const exception& e) {
			cout << "[ ERROR ] Calc error: " << e.what() << endl;
		}
	}
	else if (command == "wait") {
		int timeout = args.empty() ? 0 : stoi(args);
		if (timeout >= 300 || timeout <= 0) {
			cout << "ERROR: Setting a wait time of more than 5 minutes is prohibited." << endl;
		}
		else {
			Sleep(timeout * 1000);
		}
	}
	else if (command == "appendfile") {
		size_t eq_pos = args.find('=');
		if (eq_pos != string::npos) {
			string file_name = trim(args.substr(0, eq_pos));
			string file_val = trim(args.substr(eq_pos + 1));
			string FileWriteName;
			string varWrite;

			if (!file_name.empty() && file_name.find("Settings And System Files") == string::npos && file_name.find("Users") == string::npos) {
				FileWriteName = file_name;
			}
			else {
				cout << "ERROR: The file/path name can't be empty or contain \"Settings And System Files\" or \"Users\"" << endl;
				throw ScriptEnd{};
			}
			if (file_name.find(':') != string::npos || file_name.find("..") != string::npos) {
				cout << "ERROR: Absolute paths and '..' are forbidden" << endl;
				throw ScriptEnd{};
			}
			if (!file_val.empty() && file_val.front() == '"' && file_val.back() == '"') {
				varWrite = file_val.substr(1, file_val.length() - 2);
			}
			else {
				lock_guard<mutex> lock(ram_mutex);
				if (fake_ram.find(file_val) != fake_ram.end()) {
					fake_ram[file_val].last_access = chrono::steady_clock::now();
					varWrite = fake_ram[file_val].value;
				}
				else {
					cout << "ERROR: Var not found!" << endl;
					throw ScriptEnd{};
				}
			}
			try {
				appendFile(rootPath + "\\" + FileWriteName, varWrite);
			}
			catch (const exception& e) {
				cout << "Filesystem error: " << e.what() << endl;
				throw ScriptEnd{};
			}
		}
	}
	else if (command == "readfile") {
		size_t eq_pos = args.find('=');
		if (eq_pos != string::npos) {
			string var_name = trim(args.substr(0, eq_pos));
			string file_name = trim(args.substr(eq_pos + 1));
			string filecontent;
			if (file_name.empty() || file_name.find("Users") != string::npos) {
				cout << "ERROR: The file/path name can't be empty or contain \"Users\"" << endl;
				throw ScriptEnd{};
			}
			file_name = rootPath + "\\" + file_name;
			if (!fileExists(file_name)) {
				cout << "ERROR: File not found!" << endl;
				throw ScriptEnd{};
			}
			filecontent = readFile(file_name);

			lock_guard<mutex> lock(ram_mutex);
			fake_ram[var_name] = { filecontent, chrono::steady_clock::now() };
		}
	}
	else if (command == "writefile") {
		size_t eq_pos = args.find('=');
		if (eq_pos != string::npos) {
			string file_name = trim(args.substr(0, eq_pos));
			string file_val = trim(args.substr(eq_pos + 1));
			string FileWriteName;
			string varWrite;

			if (!file_name.empty() && file_name.find("Settings And System Files") == string::npos && file_name.find("Users") == string::npos) {
				FileWriteName = file_name;
			}
			else {
				cout << "ERROR: The file/path name can't be empty or contain \"Settings And System Files\" or \"Users\"" << endl;
				throw ScriptEnd{};
			}
			if (file_name.find(':') != string::npos || file_name.find("..") != string::npos) {
				cout << "ERROR: Absolute paths and '..' are forbidden" << endl;
				throw ScriptEnd{};
			}
			if (!file_val.empty() && file_val.front() == '"' && file_val.back() == '"') {
				varWrite = file_val.substr(1, file_val.length() - 2);
			}
			else {
				lock_guard<mutex> lock(ram_mutex);
				if (fake_ram.find(file_val) != fake_ram.end()) {
					fake_ram[file_val].last_access = chrono::steady_clock::now();
					varWrite = fake_ram[file_val].value;
				}
				else {
					cout << "ERROR: Var not found!" << endl;
					throw ScriptEnd{};
				}
			}
			try {
				writeFile(rootPath + "\\" + FileWriteName, varWrite);
			}
			catch (const exception& e) {
				cout << "Filesystem error: " << e.what() << endl;
				throw ScriptEnd{};
			}
		}
	}
	else if (command == "var") {
		size_t eq_pos = args.find('=');
		if (eq_pos != string::npos) {
			string var_name = trim(args.substr(0, eq_pos));
			string var_val = trim(args.substr(eq_pos + 1));

			if (!var_val.empty() && var_val.front() == '"' && var_val.back() == '"') {
				var_val = var_val.substr(1, var_val.length() - 2);
			}

			lock_guard<mutex> lock(ram_mutex);
			fake_ram[var_name] = { var_val, chrono::steady_clock::now() };
		}
	}
	else if (command == "end") {
		throw ScriptEnd{};
	}
	else {
		cout << "[ Arslan-Script ERROR ] Unknown command: " << command << endl;
	}
}

void runScript(const string& path) {
	if (!fileExists(path)) {
		cout << "[ ERROR ] Script file not found: " << path << endl;
		return;
	}

	ifstream file(path);
	vector<string> lines;
	string line;

	while (getline(file, line)) {
		lines.push_back(line);
	}

	if (lines.empty()) {
		cout << "[ ERROR ] Script file is empty!" << endl;
		return;
	}

	string first_line = lines.front();
	string target = "#trust";
	size_t pos = first_line.find(target);

	bool is_verified = false;

	if (pos != string::npos) {
		size_t value_start = pos + target.length();
		string result = first_line.substr(value_start);

		if (!result.empty() && result[0] == ' ') {
			result = result.substr(1);
		}
		result = trim(result);

		if (checkHash(result, EXPECTED_VERIFY_HASH)) {
			is_verified = true;
		}
	}

	if (!is_verified) {
		cout << "WARNING: Unsigned script! Do you really want to run it?" << endl;
		cout << "Y/N: ";

		char ch = _getch();
		cout << ch << endl;

		if (toupper(ch) != 'Y') {
			return;
		}
	}

	bool has_end = false;
	for (const auto& l : lines) {
		string trimmed = trim(l);
		if (trimmed == "end" || (trimmed.rfind("end", 0) == 0 && isspace(static_cast<unsigned char>(trimmed[3])))) { has_end = true; break; }
	}
	if (!has_end) {
		cout << "CRITICAL ERROR: end not found!" << endl;
		return;
	}
	size_t i = 0;
	try {
		while (i < lines.size()) {
			string trimmed = trim(lines[i]);

			size_t space_pos = trimmed.find(' ');
			string command = (space_pos == string::npos) ? trimmed : trimmed.substr(0, space_pos);
			string args = (space_pos == string::npos) ? "" : trim(trimmed.substr(space_pos + 1));

			if (command == "#endif") {
				skip_execution = false;
				i++;
				continue;
			}

			size_t inline_comment = trimmed.find("//");
			if (inline_comment == string::npos) inline_comment = trimmed.find('#');
			if (inline_comment != string::npos) {
				trimmed = trim(trimmed.substr(0, inline_comment));
			}
			if (trimmed.empty()) {
				i++;
				continue;
			}

			if (skip_execution) {
				i++;
				continue;
			}

			if (command == "while") {
				size_t pos = 0;
				bool condition = evaluateStringCondition(args);

				size_t start = i + 1;
				size_t end = start;
				int depth = 1;

				while (end < lines.size() && depth > 0) {
					string check = trim(lines[end]);
					if (check.find("while") == 0) depth++;
					else if (check.find("endwhile") == 0) depth--;
					if (depth > 0) end++;
				}

				if (depth != 0) {
					cout << "[ ERROR ] endwhile not found for while at line " << i << endl;
					return;
				}

				size_t block_start = i;
				size_t block_end = end;

				while (true) {
					size_t new_pos = 0;
					if (!evaluateStringCondition(args)) break;

					bool old_skip = skip_execution;

					for (size_t j = start; j < end; j++) {
						string block_line = trim(lines[j]);

						size_t block_comment = block_line.find("//");
						if (block_comment == string::npos) block_comment = block_line.find('#');
						if (block_comment != string::npos) {
							block_line = trim(block_line.substr(0, block_comment));
						}

						if (block_line.empty()) continue;

						size_t block_space = block_line.find(' ');
						string block_cmd = (block_space == string::npos) ? block_line : block_line.substr(0, block_space);
						string block_args = (block_space == string::npos) ? "" : trim(block_line.substr(block_space + 1));

						if (block_cmd == "if") {
							size_t if_pos = 0;
							if (!evaluateStringCondition(block_args)) {
								int if_depth = 1;
								while (j < end && if_depth > 0) {
									j++;
									string check = trim(lines[j]);
									if (check.find("if") == 0) if_depth++;
									else if (check.find("#endif") == 0) if_depth--;
								}
							}
							continue;
						}

						if (block_cmd == "#endif") {
							continue;
						}

						if (!skip_execution) {
							executeLine(lines[j]);
						}
					}

					skip_execution = old_skip;
				}

				i = block_end + 1;
				continue;
			}

			if (command == "endwhile") {
				i++;
				continue;
			}

			if (command == "if") {
				if (!evaluateStringCondition(args)) {
					skip_execution = true;
				}
				i++;
				continue;
			}

			executeLine(lines[i]);
			i++;
		}
	}
	catch (const ScriptEnd&) {
		return;
	}
}

string calculateHash(string_view input) {
	const string_view secret_pepper = "Armsoup2026ARSLANIUS"; // Yes, due to the open source code, that secret phrase isn't actually secret at all, but the SYSTEM password is 26 characters long, so it still won't be possible to crack it : )

	string data = string(input) + string(secret_pepper);

	unsigned int h0 = 0x6a09e667, h1 = 0xbb67ae85, h2 = 0x3c6ef372, h3 = 0xa54ff53a;
	unsigned int h4 = 0x510e527f, h5 = 0x9b05688c, h6 = 0x1f83d9ab, h7 = 0x5be0cd19;
	const unsigned int k[64] = {
		0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
		0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
		0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
		0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
		0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
		0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
		0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
		0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
	};

	unsigned long long bitlen = data.length() * 8;
	string padded = data;
	padded += (char)0x80;
	while ((padded.length() * 8) % 512 != 448) padded += (char)0x00;
	for (int i = 7; i >= 0; --i) padded += (char)((bitlen >> (i * 8)) & 0xFF);

	for (size_t chunk = 0; chunk < padded.length(); chunk += 64) {
		unsigned int w[64];
		for (int i = 0; i < 16; ++i) {
			w[i] = ((unsigned char)padded[chunk + i * 4] << 24) |
				((unsigned char)padded[chunk + i * 4 + 1] << 16) |
				((unsigned char)padded[chunk + i * 4 + 2] << 8) |
				((unsigned char)padded[chunk + i * 4 + 3]);
		}
		for (int i = 16; i < 64; ++i) {
			unsigned int s0 = ((w[i - 15] >> 7) | (w[i - 15] << 25)) ^ ((w[i - 15] >> 18) | (w[i - 15] << 14)) ^ (w[i - 15] >> 3);
			unsigned int s1 = ((w[i - 2] >> 17) | (w[i - 2] << 15)) ^ ((w[i - 2] >> 19) | (w[i - 2] << 13)) ^ (w[i - 2] >> 10);
			w[i] = w[i - 16] + s0 + w[i - 7] + s1;
		}
		unsigned int a = h0, b = h1, c = h2, d = h3, e = h4, f = h5, g = h6, h = h7;
		for (int i = 0; i < 64; ++i) {
			unsigned int S1 = ((e >> 6) | (e << 26)) ^ ((e >> 11) | (e << 21)) ^ ((e >> 25) | (e << 7));
			unsigned int ch = (e & f) ^ (~e & g);
			unsigned int temp1 = h + S1 + ch + k[i] + w[i];
			unsigned int S0 = ((a >> 2) | (a << 30)) ^ ((a >> 13) | (a << 19)) ^ ((a >> 22) | (a << 10));
			unsigned int maj = (a & b) ^ (a & c) ^ (b & c);
			unsigned int temp2 = S0 + maj;
			h = g; g = f; f = e; e = d + temp1; d = c; c = b; b = a; a = temp1 + temp2;
		}
		h0 += a; h1 += b; h2 += c; h3 += d; h4 += e; h5 += f; h6 += g; h7 += h;
	}

	stringstream ss;
	ss << hex << setfill('0')
		<< setw(8) << h0 << setw(8) << h1 << setw(8) << h2 << setw(8) << h3
		<< setw(8) << h4 << setw(8) << h5 << setw(8) << h6 << setw(8) << h7;
	return ss.str();
}

bool checkHash(string_view input, string_view expectedHash) {
	return calculateHash(input) == expectedHash;
}

void pause() {
	cout << "Press any key to continue...";
	char TEMP = _getch();
	cout << endl;
}

bool isWindowsTerminal() {
	HWND hwnd = GetConsoleWindow();
	if (!hwnd) return false;

	char className[64];
	if (GetClassNameA(hwnd, className, sizeof(className))) {
		if (strcmp(className, "PseudoConsoleWindow") == 0) {
			return true;
		}
	}
	return false;
}

void clearScreen() {
	HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if (!GetConsoleScreenBufferInfo(hConsole, &csbi)) return;

	if (isWindowsTerminal()) {
		printf("\x1b[H\x1b[2J\x1b[3J");
	}
	else {
		COORD coordScreen = { 0, 0 };
		DWORD cCharsWritten;
		DWORD dwConSize = (csbi.srWindow.Right - csbi.srWindow.Left + 1) *
			(csbi.srWindow.Bottom - csbi.srWindow.Top + 1);
		FillConsoleOutputAttribute(hConsole, csbi.wAttributes, dwConSize, coordScreen, &cCharsWritten);
		WriteConsoleOutputCharacterA(hConsole, "", 0, coordScreen, &cCharsWritten);
		FillConsoleOutputCharacter(hConsole, (TCHAR)' ', dwConSize, coordScreen, &cCharsWritten);
		SetConsoleCursorPosition(hConsole, coordScreen);
	}
}

void setColor(string_view colorCode) {
	HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
	int color;
	auto [ptr, ec] = from_chars(colorCode.data(), colorCode.data() + colorCode.size(), color, 16);
	if (ec != errc()) {
		color = 7;
	}
	SetConsoleTextAttribute(hConsole, (WORD)color);

	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if (!GetConsoleScreenBufferInfo(hConsole, &csbi)) return;
	DWORD cells = csbi.dwSize.X * csbi.dwSize.Y;
	COORD home = { 0, 0 };
	DWORD written;
	FillConsoleOutputAttribute(hConsole, (WORD)color, cells, home, &written);
}

void INITSESSION0() {
	hSession0Buffer = CreateConsoleScreenBuffer(
		GENERIC_READ | GENERIC_WRITE,
		0, NULL,
		CONSOLE_TEXTMODE_BUFFER,
		NULL
	);
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	GetConsoleScreenBufferInfo(hSession0Buffer, &csbi);
	DWORD written;
	COORD home = { 0, 0 };
	DWORD cells = csbi.dwSize.X * csbi.dwSize.Y;
	FillConsoleOutputCharacterA(hSession0Buffer, ' ', cells, home, &written);
	FillConsoleOutputAttribute(hSession0Buffer, 0x0E, cells, home, &written);
	SetConsoleCursorPosition(hSession0Buffer, home);
	SetConsoleTextAttribute(hSession0Buffer, 0x0E);
}

void WriteToSession0(const string& text) {
	if (!hSession0Buffer) return;

	CONSOLE_SCREEN_BUFFER_INFO csbi;
	GetConsoleScreenBufferInfo(hSession0Buffer, &csbi);

	if (csbi.dwCursorPosition.Y >= csbi.dwSize.Y - 1) {
		SMALL_RECT scrollRect = { 0, 1, (SHORT)(csbi.dwSize.X - 1), (SHORT)(csbi.dwSize.Y - 1) };
		CHAR_INFO fill;
		fill.Char.AsciiChar = ' ';
		fill.Attributes = csbi.wAttributes;
		COORD dest = { 0, 0 };
		ScrollConsoleScreenBufferA(hSession0Buffer, &scrollRect, NULL, dest, &fill);
		csbi.dwCursorPosition.Y = csbi.dwSize.Y - 1;
		SetConsoleCursorPosition(hSession0Buffer, csbi.dwCursorPosition);
	}

	DWORD written;
	WriteConsoleA(hSession0Buffer, text.c_str(), (DWORD)text.length(), &written, NULL);
	WriteConsoleA(hSession0Buffer, "\r\n", 2, &written, NULL);
}

void loadBCD() {
	bcdPath = configRoot + "\\BCD";
	if (!fileExists(bcdPath)) return;

	ifstream bcd(bcdPath);
	string line;
	while (getline(bcd, line)) {
		size_t sep = line.find('=');
		if (sep == string::npos) continue;
		string key = line.substr(0, sep);
		string value = line.substr(sep + 1);

		if (value.empty()) continue;

		try {
			if (key == "BOOT_TIMEOUT") bootTimeout = stoi(value);
			else if (key == "DEFAULT_MODE") defaultMode = stoi(value);
			else if (key == "LAST_SUCCESSFUL_MODE") lastSuccessfulMode = stoi(value);
			else if (key == "FAST_BOOT") {
				if (value == "false" || value == "0") {
					fastBoot = false;
				}
				else if (value == "true" || value >= "1") {
					fastBoot = true;
				}
				else {
					fastBoot = fastBoot;
				}
			}
			else if (key == "DRIVER_LOAD_OFF") {
				if (value == "false" || value == "0") {
					DriverloadOFF = false;
				}
				else if (value == "true" || value >= "1") {
					DriverloadOFF = true;
				}
				else DriverloadOFF = DriverloadOFF;
			}
			else if (key == "BOOT_COUNT") bootcount = stoi(value);
			else if (key == "BOOT_COUNT_SUC") successfulboot = stoi(value);
		}
		catch (...) {
			continue;
		}
	}
}

void print_slow(string_view text, int delay) {
	timeBeginPeriod(1);
	for (char c : text) {
		cout << c << flush;
		Sleep(delay);
	}
	cout << endl;
	timeEndPeriod(1);
}

bool isRestForGuest(string_view target) {
	if (!IsGuest()) return 0;
	error_code ec;

	auto y = fs::weakly_canonical(fs::path(CurrentPath) / fs::path(target), ec).wstring();
	if (ec) return 1;

	auto z = fs::weakly_canonical(fs::path(userHome), ec).wstring();
	if (ec) return 1;

	auto x = [](wstring& p) {
		DWORD len = GetLongPathNameW(p.c_str(), nullptr, 0);
		if (len > 0) {
			wstring buf(len, L'\0');
			if (GetLongPathNameW(p.c_str(), buf.data(), len) > 0) {
				buf.pop_back();
				p = move(buf);
			}
		}
		if (!p.empty()) CharLowerBuffW(p.data(), static_cast<DWORD>(p.size()));
		};

	x(y);
	x(z);

	if (z.size() > 3 && z.back() == L'\\') z.pop_back();
	if (y.size() < z.size()) return 1;
	if (y.compare(0, z.size(), z) != 0) return 1;
	if (y.size() > z.size() && y[z.size()] != L'\\') return 1;

	return 0;
}

bool isProtectedPath(const fs::path& target) {
	fs::path protectedDir = fs::weakly_canonical(fs::path(rootPath) / "Settings And System Files");
	fs::path targetPath = fs::weakly_canonical(target);

	auto relInside = fs::relative(targetPath, protectedDir);
	bool isInsideOrSelf = (targetPath == protectedDir) ||
		(!relInside.empty() && relInside != "." && relInside.begin()->native() != L"..");

	auto relParent = fs::relative(protectedDir, targetPath);
	bool isParentOfProtected = (!relParent.empty() && relParent != "." && relParent.begin()->native() != L"..");

	return isInsideOrSelf || isParentOfProtected;
}

DWORD LSASS(string_view action, string* out, const string& user, string_view additional) {
	static recursive_mutex lsass_mutex;
	lock_guard<recursive_mutex> lock(lsass_mutex);
	if (action == "Init") {
		if (!fileExists(SAMPath)) { writeLog("LSASS: ERROR: SAM not found!", "CRITICAL"); return ERROR_INIT; }
		sam_cache = readFile(SAMPath);
		if (sam_cache.empty()) {
			sam_loaded = 0;
			writeLog("LSASS: ERROR: SAM empty!", "CRITICAL");
			return ERROR_INIT;
		}
		sam_loaded = 1;
		writeLog("LSASS: loaded", "INFO");
		return SUCCESS_INIT;
	}
	else if (action == "Reload") {
		return LSASS("Init", nullptr, "", "");
	}
	else if (action == "CheckSAM") {
		if (!fileExists(SAMPath)) return ERROR_SAM;
		string cache;
		LSASS("readSAM", &cache, "", "");
		string sam = trim(sam_cache);
		cache = trim(cache);
		if (sam.empty()) return ERROR_SAM;
		if (cache != sam) return ERROR_SAM;
		return SUCCESS_SAM;
	}
	else if (action == "CheckPass" || action == "CheckPassNoLog") {
		if (!sam_loaded) return ERROR_CHECK_PASSWORD;
		istringstream iss(sam_cache);
		string line;
		bool found = 0;
		string storedHash;

		while (getline(iss, line)) {
			line = trim(line);
			if (line.find(user + " =") == 0 || line.find(user + "=") == 0) {
				size_t eqPos = line.find('=');
				storedHash = trim(line.substr(eqPos + 1));
				found = 1;
				break;
			}
		}
		if (!found) {
			if (action != "CheckPassNoLog") writeLog("LSASS: ERROR: User " + user + " not found!", "AUDIT");
			return USER_NOT_FOUND;
		}
		if (checkHash(additional, storedHash)) {
			if (action != "CheckPassNoLog") writeLog("LSASS: Successful " + user + " user login ", "AUDIT");
			return SUCCESS_CHECK_PASSWORD;
		}
		else {
			if (action != "CheckPassNoLog") writeLog("LSASS: An incorrect password was entered for user " + user, "AUDIT");
			return ERROR_CHECK_PASSWORD;
		}
	}
	else if (action == "CreateToken" || action == "CreateTokenNoPass") {
		string oldToken = GetSID();
		Token.sid = GenerateSID(user);
		if (Token.sid != "S-7-0-18" && Token.sid != "S-7-0-19" && Token.sid != "S-7-0-20" && Token.sid != "S-7-0-8" && Token.sid != "S-7-0-1") {
			if (action != "CreateTokenNoPass") {
				if (LSASS("CheckPassNoLog", nullptr, user, additional) != SUCCESS_CHECK_PASSWORD) { Token.sid = oldToken; return ERROR_ACCESS_DENIED_TOKEN; }
			}
		}

		if (user == "SYSTEM" ||
			user == "BarOS AUTHORITY\\SYSTEM" || user == "BarOS SERVICE\\TrustedInstaller" ||
			user == "BarOS AUTHORITY\\LogonAuthorityUser" || user == "BarOS\\KERNEL") {
			Token.privilege = PRIV_SYSTEM;
		}
		else if (user == "GUEST") {
			Token.privilege = PRIV_GUEST;
		}
		else if (user == "SYSTEM ADMINISTRATOR" || (user == adminUser && user != "GUEST") || !enableLua) {
			Token.privilege = PRIV_ADMIN;
		}
		else if (user == "BarOS SERVICE\\SysPulse") {
			Token.privilege = PRIV_LOCALSERVICE;
		}
		else if (user == "BarOS SERVICE\\NetMonitor") {
			Token.privilege = PRIV_NETWORKSERVICE;
		}
		else {
			if (enableLua) Token.privilege = PRIV_USER;
			else Token.privilege = PRIV_ADMIN;
		}
		return SUCCESS_CREATE_TOKEN;
	}
	else if (action == "readSAM") {
		if (!sam_loaded) return ERROR_SAM;
		if (!out) return ERROR_SAM;
		*out = sam_cache;
		if (!out->empty()) return SUCCESS_SAM;
		else return ERROR_SAM;
	}
	else if (action == "appendSAM") {
		if (additional.empty()) return ERROR_SAM;
		appendFile(SAMPath, additional);
		LSASS("Reload", nullptr, "", "");
		return SUCCESS_SAM;
	}
	else if (action == "delSAM") {
		if (!sam_loaded) return ERROR_SAM;
		istringstream iss(sam_cache);
		string line, newKernel;
		while (getline(iss, line)) {
			if (line.find(user + " =") != 0 && line.find(user + "=") != 0) {
				newKernel += line + "\n";
			}
		}
		writeFile(SAMPath, newKernel);
		LSASS("Reload", nullptr, "", "");
		return SUCCESS_SAM;
	}
	else if (action == "writeSAM") {
		if (additional.empty()) return ERROR_SAM;
		writeFile(SAMPath, additional);
		LSASS("Reload", nullptr, "", "");
		return SUCCESS_SAM;
	}
	return UNKNOWN_ACTION;
}

atomic<int> aliveServices{ 0 };

void EmShut(const string& name) {
	isServicesRunning = 0;
	acpiRequest = 1;
	Sleep(5000);
	clearScreen();
	cout << "EMERGENCY SHUTDOWN" << endl;
	Sleep(1500);
	writeLog("SERVICES: The " + name + " service has stopped.", "INFO");
	TerminateThread(hSession1, 0);
}

DWORD WINAPI svchost(LPVOID param) {
	string name = param ? *(string*)param : "";
	if (param) delete (string*)param;
	auto setMyStatus = [&](bool status) {
		if (name == "SysPulse") isSysPulseActive = status;
		else if (name == "NetMonitor") isNetMonitorActive = status;
		else if (name == "TrustedInstaller") isTrustedInsActive = status;
		else if (name == "ARSUpdate") isARSUpdateActive = status;
		else if (name == "MemoryGuard") isMemGuardActive = status;
		else if (name == "LSASSSecurityChecker") isLSCActive = status;
		};
	try {
		writeLog("SERVICES: " + name + " service started", "INFO");
		setMyStatus(1);
		while (isServicesRunning) {
			if ((rec || diagnostic != 0) || name == Terminationservice) break;
			if (safeMode) {
				if (name != "TrustedInstaller" && name != "LSASSSecurityChecker" && name != "MemoryGuard") break;
			}

			if (name == "SysPulse") {
				if (getrand(0, 120) == 26) {
					WriteToSession0("SysPulse: HEALTH_OK");
					writeLog("BarOS SERVICE\\SysPulse: System Health OK", "INFO");
				}
				const size_t MAX_LOG_SIZE_SYS = 10240;
				if (fs::exists(logPath) && fs::file_size(logPath) > MAX_LOG_SIZE_SYS) {
					fs::remove(logPath);
					writeLog("BarOS SERVICE\\SysPulse: LOG_CLEARED", "INFO");
				}
				Sleep(5000);
			}
			else if (name == "NetMonitor") {
				if (getrand(0, 120) == 26) {
					int rc = system("ping -n 1 google.com >nul 2>&1");
					if (rc != 0) {
						WriteToSession0("NetMonitor: NET_OFFLINE");
						writeLog("BarOS SERVICE\\NetMonitor: OFFLINE", "INFO");
					}
					else {
						WriteToSession0("NetMonitor: NET_ONLINE");
						writeLog("BarOS SERVICE\\NetMonitor: ONLINE", "INFO");
					}
				}
				Sleep(5000);
			}
			else if (name == "TrustedInstaller") {
				bool ins_err = 0;
				if (!fileExists(SAMPath)) ins_err = 1;
				if (!fileExists(regPath)) ins_err = 1;
				if (!fileExists(bcdPath)) ins_err = 1;

				if (ins_err) {
					WriteToSession0("TrustedInstaller: INTEGRITY_VIOLATION");
					writeLog("BarOS SERVICE\\TrustedInstaller: Integrity violation detected!", "CRITICAL");
					if (!fileExists(SAMPath)) {
						string recovery;
						DWORD res = LSASS("readSAM", &recovery, "", "");
						if (res == SUCCESS_SAM && !recovery.empty()) {
							LSASS("writeSAM", nullptr, "", recovery);
							WriteToSession0("TrustedInstaller: SAM_RESTORED");
							writeLog("BarOS SERVICE\\TrustedInstaller: SAM has been restored with all data!", "INFO");
						}
						else {
							stringstream kernel_ins;
							kernel_ins << "SYSTEM = " << EXPECTED_SYSTEM_HASH << endl;
							kernel_ins << "SYSTEM ADMINISTRATOR = " << EXPECTED_ADMIN_HASH << endl;
							LSASS("writeSAM", nullptr, "", kernel_ins.str());
						}
					}
					if (!fileExists(bcdPath)) {
						saveBCD();
					}
					if (!fileExists(regPath)) {
						stringstream reg_ins;
						reg_ins << "SYSTEM_COLOR=0e" << endl;
						reg_ins << "ADMIN_COLOR=4f" << endl;
						reg_ins << "USER_COLOR=1f" << endl;
						reg_ins << "ENABLE_LUA=" << enableLua << endl;
						reg_ins << "LOCKDOWN=" << lockdown << endl;
						reg_ins << "ENABLE_ANON_LOGIN=" << EnableAnonymousLogin << endl;
						reg_ins << "ADMIN_USER=" << adminUser << endl;
						reg_ins << "SETUP=" << setup << endl;
						reg_ins << "REG_VERSION=" << REG_VERSION << endl;
						writeFile(regPath, reg_ins.str());
					}
					if (!dirExists(HomeDefault)) {
						string Path = HomeDefault + "\\USER_DATA\\BAROS_USER_DATA.sys";
						fs::create_directories(HomeDefault + "\\USER_DATA");
						stringstream ss;
						ss << "LOGOUT_TIMEOUT=60" << endl;
						ss << "USER_DEFAULT_HOME=" << endl;
						ss << "COLOR=" << color_user << endl;
						ss << "ENABLE_AUTORUN=1" << endl;
						writeFile(Path, ss.str());
					}
					WriteToSession0("TrustedInstaller: AUTO_REPAIR_OK");
					writeLog("BarOS SERVICE\\TrustedInstaller: AUTO_REPAIR_SUCCESS", "INFO");
				}
				Sleep(5000);
			}
			else if (name == "ARSUpdate") {
				if (getrand(0, 240) == 16) RunArsUpdateOnce();
				Sleep(5000);
			}
			else if (name == "MemoryGuard") {
				static int fail_count = 0;
				if (!IsMemoryAvailable()) {
					fail_count++;
					WriteToSession0("MemoryGuard: LOW_MEM " + to_string(fail_count) + "/5");
					writeLog("BarOS SERVICE\\MemoryGuard: LOW_MEMORY (" + to_string(fail_count) + "/5)", "CRITICAL");
					if (fail_count >= 5) {
						WriteToSession0("MemoryGuard: CRIT_MEM_SHUTDOWN");
						writeLog("BarOS SERVICE\\MemoryGuard: Critical memory failure, shutting down.", "CRITICAL");
						setMyStatus(0);
						EmShut(name);
						return 0;
					}
				}
				else fail_count = 0;
				Sleep(5000);
			}
			else if (name == "LSASSSecurityChecker") {
				auto trigx = [&]() {
					WriteToSession0("LSASC: ANTIHACK_OFF -> ESHUT");
					writeLog("BarOS SERVICE\\LSASSSecurityChecker: Process memory protection is disabled! Emergency shutdown!", "CRITICAL");
					setMyStatus(0);
					EmShut(name);
					};
				if (g_hAntiHackThread != nullptr && WaitForSingleObject(g_hAntiHackThread, 0) == WAIT_OBJECT_0) {
					trigx();
				}
				if (!g_antiHackAlive) {
					Sleep(1500);
					if (!g_antiHackAlive) {
						trigx();
					}
				}
				g_antiHackAlive = 0;
				if (getrand(0, 30) == 16) {
					DWORD res = LSASS("CheckSAM", nullptr, "", "");
					if (res == ERROR_SAM) g_samViolation = 1;
				}
				Sleep(5000);
			}
			else {
				Sleep(1000);
			}
		}
		writeLog("SERVICES: The " + name + " service has stopped.", "INFO");
	}
	catch (...) {
		writeLog("SERVICES: The " + name + " service terminated with an error.", "CRITICAL");
	}
	setMyStatus(0);
	aliveServices--;
	return 0;
}

void SERVICES(const string& ServiceToStart) {
	Terminationservice.clear();
	auto spawn = [](const string& name) {
		string* arg = new string(name);
		HANDLE h = CreateThread(NULL, 0, svchost, arg, 0, NULL);
		if (h == NULL) {
			delete arg;
			aliveServices--;
			writeLog("SERVICES: failed to spawn " + name, "WARNING");
		}
		else CloseHandle(h);
		};
	isServicesRunning = true;
	if (ServiceToStart.empty()) {
		if (aliveServices > 0) return;
		aliveServices = 6;

		spawn("SysPulse");
		spawn("NetMonitor");
		spawn("TrustedInstaller");
		spawn("ARSUpdate");
		spawn("MemoryGuard");
		spawn("LSASSSecurityChecker");
	}
	else {
		aliveServices++;
		spawn(ServiceToStart);
	}
}

struct SessionEnd {
	int action;   // 0 = logout, 1 = shutdown, 2 = reboot, 5 = recovery
};

DWORD WINAPI Session1(LPVOID) {
	try {
		if (rec || earlycons || diagnostic != 0) {
			if (acpiRequest != 0) return 0;
			interfaceScreen();
		}
		else if (!requestFromResume && !rec && !earlycons && diagnostic == 0) {
			logonScreen();
			if (acpiRequest != 0) return 0;

			interfaceScreen();
		}
		else {
			ResumeRing3();
			if (acpiRequest != 0) return 0;
			interfaceScreen();
		}
	}
	catch (const SessionEnd&) {}
	catch (const exception& e) {
		cout << "CRITICAL ERROR: Unfortunately, your session was interrupted due to an error; work can't continue, and unsaved data will be lost." << endl;
		cout << "The cause of the error is exception " << e.what() << endl;
		writeLog("Unexpected session termination with exception " + string(e.what()), "CRITICAL");
		pause();
	}
	catch (...) {
		cout << "CRITICAL ERROR: Unfortunately, your session was interrupted due to an error; work can't continue, and unsaved data will be lost." << endl;
		writeLog("Unexpected session termination", "CRITICAL");
		pause();
	}
	return 0;
}

void DisableServices() {
	isServicesRunning = 0;
	for (int i = 0; i < 100 && aliveServices > 0; i++) {
		Sleep(100);
	}
	if (acpiRequest != 1) arslogon("SystemShutdown", "", "");
}

void SMSS() {
	setColor("0e");
	Sleep(200);
	clearScreen();
	setColor("60");
	INITSESSION0();
	Sleep(120);
	setColor("0f");
	arsinit("main");
	while (true) {
		threadSMSSid = NULL;
		hSession1 = CreateThread(NULL, 0, Session1, NULL, 0, &threadSMSSid);
		if (hSession1 == NULL || oldSMSSid == threadSMSSid) {
			clearScreen();
			cout << "Critical error in the Session Manager subsystem! Further startup is impossible." << endl;
			writeLog("SMSS: Critical error in the Session Manager subsystem!", "CRITICAL");
			pause();
			bsod("DIED");
			return;
		}
		writeLog("SMSS: Start of session " + to_string(threadSMSSid), "INFO");
		WaitForSingleObject(hSession1, INFINITE);
		CloseHandle(hSession1);
		writeLog("SMSS: End of session " + to_string(threadSMSSid), "INFO");
		threadSMSSid = NULL;

		if (acpiRequest != 0) {
			DisableServices();
			if (acpiRequest == 1 || acpiRequest == 2) {
				shutdownScreen();
				return;
			}
			if (acpiRequest == 5) {
				recoveryEnv();
			}
			if (acpiRequest == 19) {
				bsod("19");
			}
		}
		oldSMSSid = threadSMSSid;
	}
}

void arsinit(string_view action) {
	if (action == "main") {
		writeLog("ARSINIT: Initializing system components", "INFO");
		if (!rec && diagnostic == 0 && !earlycons) {
			writeLog("ARSINIT: Starting SERVICES", "INFO");
			isTrustedInsActive = 0;
			isNetMonitorActive = 0;
			isSysPulseActive = 0;
			isARSUpdateActive = 0;
			isMemGuardActive = 0;
			isLSCActive = 0;
			ServActive = nullptr;
			if (safeMode) {
				SERVICES("TrustedInstaller");
				SERVICES("MemoryGuard");
				SERVICES("LSASSSecurityChecker");
			}
			else {
				SERVICES("");
			}
			Sleep(150);
		}
		else isServicesRunning = 0;
		writeLog("ARSINIT: Starting LSASS", "INFO");
		DWORD res = LSASS("Init", nullptr, "", "");
		if (safeMode || (!rec && !earlycons)) {
			check_all();
			if (res == ERROR_INIT) {
				writeLog("ARSINIT: LSASS failed to start", "CRITICAL");
				bsod("DIED");
			}
		}
		Sleep(100);
		writeLog("ARSINIT: Starting ArsLogon", "INFO");
		arslogon("init", "", "");
		writeLog("ARSINIT: System initialization complete", "INFO");
	}
	else if (action == "shutdown") {
		writeLog("ARSINIT: System shutdown requested.", "INFO");
		acpiRequest = 1;
		throw SessionEnd{ 1 };
	}
	else if (action == "reboot") {
		writeLog("ARSINIT: A system reboot has been requested.", "INFO");
		acpiRequest = 2;
		throw SessionEnd{ 2 };
	}
	else bsod("DIED");
}

void SaveBSODRunnerScore(int score) {
	if (score <= 0) return;

	int TOP_SIZE = 5;
	string topPath = rootPath + "\\bsodrunner.top";

	struct Entry { string user; int score = 0; };
	vector<Entry> top;

	if (fileExists(topPath)) {
		ifstream f(topPath);
		string line;
		while (getline(f, line)) {
			line = trim(line);
			if (line.empty()) continue;
			size_t eq = line.find('=');
			if (eq == string::npos) continue;
			try {
				Entry e;
				e.user = trim(line.substr(0, eq));
				e.score = stoi(trim(line.substr(eq + 1)));
				if (!e.user.empty()) top.push_back(e);
			}
			catch (...) { continue; }
		}
	}

	bool found = false;
	for (auto& e : top) {
		if (e.user == currentUser) {
			if (score > e.score) e.score = score;
			found = true;
			break;
		}
	}
	if (!found) top.push_back({ currentUser, score });

	sort(top.begin(), top.end(), [](const Entry& a, const Entry& b) {
		return a.score > b.score;
		});
	if ((int)top.size() > TOP_SIZE) top.resize(TOP_SIZE);

	stringstream ss;
	for (const auto& e : top) {
		ss << e.user << "=" << e.score << endl;
	}
	writeFile(topPath, ss.str());
}

string GenerateSID(string_view user) {
	string hash = calculateHash(CODENAME_DEFAULT);
	unsigned int a = stoul(hash.substr(0, 8), nullptr, 16);
	unsigned int b = stoul(hash.substr(8, 8), nullptr, 16);
	unsigned int c = stoul(hash.substr(16, 8), nullptr, 16);
	string domain = to_string(a) + "-" + to_string(b) + "-" + to_string(c);
	if (user == "LogonAuthorityUser" || user == "BarOS AUTHORITY\\LogonAuthorityUser") return "S-7-0-8";
	if (user == "SYSTEM" || user == "BarOS AUTHORITY\\SYSTEM") return "S-7-0-9";
	if (user == "KERNEL" || user == "BarOS\\KERNEL") return "S-7-0-1";
	if (user == "BarOS SERVICE\\TrustedInstaller") return "S-7-0-18";
	if (user == "BarOS SERVICE\\SysPulse") return "S-7-0-19";
	if (user == "BarOS SERVICE\\NetMonitor") return "S-7-0-20";
	if (user == "SYSTEM ADMINISTRATOR") return "S-7-0-50-" + domain + "-500";
	if (user == "GUEST") return "S-7-0-50-" + domain + "-501";
	string sam;
	LSASS("readSAM", &sam, "", "");
	istringstream iss(sam);
	string line;
	int userIndex = 0;
	bool found = 0;

	while (getline(iss, line)) {
		line = trim(line);
		if (line.empty()) continue;

		size_t eqPos = line.find('=');
		if (eqPos == string::npos) continue;

		string username = trim(line.substr(0, eqPos));

		if (username == "SYSTEM" || username == "SYSTEM ADMINISTRATOR" || username == "GUEST") continue;

		if (username == user) {
			found = 1;
			break;
		}
		userIndex++;
	}
	if (!found) return "";
	int rid = 1000 + userIndex;
	string sid = "S-7-0-50-" + domain + "-" + to_string(rid);
	return sid;
}

void BSOD_Runner() {
	const int H = 10, W = 20;
	char field[H][W];
	int files = 15, score = 0, level = 1;
	int px = 0, py = 0, spawnInterval = 4;

	for (int i = 0; i < H; i++)
		for (int j = 0; j < W; j++)
			field[i][j] = '.';

	for (int i = 0; i < files; i++) {
		int x, y;
		do {
			x = getrand(0, W - 1);
			y = getrand(0, H - 1);;
		} while ((x == px && y == py) || field[y][x] == 'F');
		field[y][x] = 'F';
	}
	field[py][px] = 'T';

	auto lastSpawn = chrono::steady_clock::now();
	auto lastLevelUp = chrono::steady_clock::now();

	while (true) {
		auto now = chrono::steady_clock::now();

		if (chrono::duration_cast<chrono::seconds>(now - lastSpawn).count() >= spawnInterval) {
			int x, y, attempts = 0;
			do {
				x = getrand(0, W - 1);
				y = getrand(0, H - 1);
				attempts++;
			} while ((field[y][x] != '.' || (x == px && y == py)) && attempts < 100);
			if (field[y][x] == '.') {
				field[y][x] = 'F';
				files++;
				lastSpawn = now;
			}
		}

		if (score > 0 && score % 10 == 0 && chrono::duration_cast<chrono::seconds>(now - lastLevelUp).count() >= 2) {
			level++;
			spawnInterval = max(1, spawnInterval - 1);
			lastLevelUp = now;
		}

		clearScreen();
		setColor("0f");
		cout << "======================================================================================================================" << endl;
		cout << "                                                    BSOD RUNNER" << endl;
		cout << "======================================================================================================================" << endl;
		cout << "  Level: " << level << "  |  Score: " << score << "  |  Files: " << files << "/60" << endl;
		cout << "----------------------------------------------------------------------------------------------------------------------" << endl;
		for (int i = 0; i < H; i++) {
			cout << "  ";
			for (int j = 0; j < W; j++) cout << field[i][j];
			cout << endl;
		}
		cout << "----------------------------------------------------------------------------------------------------------------------" << endl;
		cout << "  WASD - Move  |  SPACE - Clean  |  Q/ESC - Quit" << endl;
		cout << "======================================================================================================================" << endl;

		char key = _getch();
		if (key == 'q' || key == 27) {
			string topPath = rootPath + "\\bsodrunner.top";
			SaveBSODRunnerScore(score);
			clearScreen();
			applyColor();
			cout << "======================================================================================================================" << endl;
			cout << "                                              BSOD RUNNER | TOP-5" << endl;
			cout << "======================================================================================================================" << endl;

			if (!fileExists(topPath)) {
				cout << "  No scores yet. Be the first!" << endl;
				cout << "======================================================================================================================" << endl;
				return;
			}
			string content = readFile(topPath);
			istringstream iss(content);
			string line;
			int place = 1;

			while (getline(iss, line) && place <= 5) {
				line = trim(line);
				if (line.empty()) continue;
				size_t eq = line.find('=');
				if (eq == string::npos) continue;

				string user = trim(line.substr(0, eq));
				string score = trim(line.substr(eq + 1));

				if (user.empty()) continue;

				cout << "  " << place << ". " << user;
				for (size_t i = user.length(); i < 40; i++) cout << ' ';
				cout << score << endl;
				place++;
			}

			if (place == 1) {
				cout << "  No scores yet. Be the first!" << endl;
			}
			cout << "======================================================================================================================" << endl;
			return;
		}

		int nx = px, ny = py;
		if (key == 'w') ny--;
		else if (key == 's') ny++;
		else if (key == 'a') nx--;
		else if (key == 'd') nx++;
		else if (key == ' ') {
			bool cleaned = false;
			int dirs[4][2] = { {-1,0},{1,0},{0,-1},{0,1} };
			for (int i = 0; i < 4; i++) {
				int checkX = px + dirs[i][0];
				int checkY = py + dirs[i][1];
				if (checkX >= 0 && checkX < W && checkY >= 0 && checkY < H) {
					if (field[checkY][checkX] == 'F') {
						field[checkY][checkX] = '.';
						files--;
						score++;
						cleaned = true;
						break;
					}
				}
			}
			if (!cleaned) {
				cout << "\nNo file nearby to clean!" << endl;
				Sleep(200);
			}
			if (files == 0) {
				SaveBSODRunnerScore(score);
				setColor("2f");
				cout << "\n======================================================================================================================" << endl;
				cout << "                                                TEMP IS CLEAN! YOU WIN!" << endl;
				cout << "======================================================================================================================" << endl;
				cout << "  Final Score: " << score << "  |  Level: " << level << endl;
				cout << "======================================================================================================================" << endl;
				break;
			}
			continue;
		}
		else continue;

		if (nx < 0 || nx >= W || ny < 0 || ny >= H) continue;

		if (field[ny][nx] == 'F') {
			cout << "\nCan't walk through files! Clean them first!" << endl;
			Sleep(200);
			continue;
		}

		field[py][px] = '.';
		px = nx; py = ny;
		field[py][px] = 'T';

		if (files >= 60) {
			bsod("");
			break;
		}
	}
	cout << "\n  Press any key to return to ARSLANIUS...";
	char TEMP = _getch();
	applyColor();
	return;
}

int readKey() {
	int c = _getch();
	if (c == 0 || c == 224) {
		switch (_getch()) {
		case 72: return UP;
		case 80: return DOWN;
		case 75: return LEFT;
		case 77: return RIGHT;
		case 83: return DEL;
		case 71: return HOME;
		case 79: return END;
		}
		return 0;
	}
	return c;
}

string CheckForUpdates() {
	HINTERNET hSession = WinHttpOpen(
		L"ARSLANIUS-Update/1.0",
		WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
		WINHTTP_NO_PROXY_NAME,
		WINHTTP_NO_PROXY_BYPASS, 0);
	if (!hSession) return "";

	HINTERNET hConnect = WinHttpConnect(
		hSession,
		L"api.github.com",
		INTERNET_DEFAULT_HTTPS_PORT, 0);
	if (!hConnect) { WinHttpCloseHandle(hSession); return ""; }

	HINTERNET hRequest = WinHttpOpenRequest(
		hConnect,
		L"GET",
		L"/repos/Armsoup/ARSLANIUS_C-Plus_Plus/releases/latest",
		NULL, WINHTTP_NO_REFERER,
		WINHTTP_DEFAULT_ACCEPT_TYPES,
		WINHTTP_FLAG_SECURE);
	if (!hRequest) { WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession); return ""; }

	WinHttpAddRequestHeaders(hRequest,
		L"User-Agent: ARSLANIUS-Update",
		-1L, WINHTTP_ADDREQ_FLAG_ADD);

	if (!WinHttpSendRequest(hRequest,
		WINHTTP_NO_ADDITIONAL_HEADERS, 0,
		WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
		WinHttpCloseHandle(hRequest);
		WinHttpCloseHandle(hConnect);
		WinHttpCloseHandle(hSession);
		return "";
	}

	if (!WinHttpReceiveResponse(hRequest, NULL)) {
		WinHttpCloseHandle(hRequest);
		WinHttpCloseHandle(hConnect);
		WinHttpCloseHandle(hSession);
		return "";
	}

	string response;
	DWORD dwSize = 0;
	do {
		DWORD dwDownloaded = 0;
		WinHttpQueryDataAvailable(hRequest, &dwSize);
		if (dwSize == 0) break;
		char* buffer = new char[dwSize + 1];
		ZeroMemory(buffer, dwSize + 1);
		WinHttpReadData(hRequest, buffer, dwSize, &dwDownloaded);
		response += buffer;
		delete[] buffer;
	} while (dwSize > 0);

	WinHttpCloseHandle(hRequest);
	WinHttpCloseHandle(hConnect);
	WinHttpCloseHandle(hSession);

	return response;
}

string ParseTagName(string_view json) {
	size_t pos = json.find("\"tag_name\":\"");
	if (pos == string::npos) return "";
	pos += 12;
	size_t end = json.find('"', pos);
	if (end == string::npos) return "";
	return string(json.substr(pos, end - pos));
}

int ParseBuildNumber(string_view s) {
	string digits;
	for (char c : s) if (isdigit(c)) digits += c;
	if (digits.empty()) return 0;
	try { return stoi(digits); }
	catch (...) { return 0; }
}

bool IsNewerAvailable(string_view remoteTag, string_view localBuild) {
	int remote = ParseBuildNumber(remoteTag);
	int local = ParseBuildNumber(localBuild);
	return remote > local;
}

void RunArsUpdateOnce() {
	string json = CheckForUpdates();
	if (json.empty()) {
		writeLog("BarOS SERVICE\\ARSUpdate: Check failed (no response)", "WARNING");
		return;
	}
	string tag = ParseTagName(json);
	if (tag.empty()) {
		writeLog("BarOS SERVICE\\ARSUpdate: Check failed (no tag)", "WARNING");
		return;
	}
	if (IsNewerAvailable(tag, currentBuild)) {
		writeLog("BarOS SERVICE\\ARSUpdate: New version available: " + tag, "INFO");
		writeFile(configRoot + "\\update.available", tag);
	}
	else {
		writeLog("BarOS SERVICE\\ARSUpdate: Up to date (" + currentBuild + ")", "INFO");
	}
}

string ParseDownloadUrl(const string& json, const string& assetName) {
	string needle = "\"name\":\"" + assetName + "\"";
	size_t pos = json.find(needle);
	if (pos == string::npos) return "";

	size_t urlPos = json.find("\"browser_download_url\":\"", pos);
	if (urlPos == string::npos) return "";
	urlPos += 24;

	size_t end = json.find('"', urlPos);
	if (end == string::npos) return "";

	string url = json.substr(urlPos, end - urlPos);

	string clean;
	for (size_t i = 0; i < url.size(); i++) {
		if (url[i] == '\\' && i + 1 < url.size() && url[i + 1] == '/') {
			continue;
		}
		clean += url[i];
	}
	return clean;
}

bool DownloadFile(const string& url, const string& destPath) {
	bool https = url.find("https://") == 0;
	string rest = url.substr(https ? 8 : 7);
	size_t slash = rest.find('/');
	if (slash == string::npos) return false;
	wstring host(rest.begin(), rest.begin() + slash);
	wstring path(rest.begin() + slash, rest.end());

	HINTERNET hSession = WinHttpOpen(L"ARSLANIUS-Update/1.0",
		WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
		WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!hSession) return false;

	HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(),
		https ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT, 0);
	if (!hConnect) { WinHttpCloseHandle(hSession); return false; }

	HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(),
		NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
		https ? WINHTTP_FLAG_SECURE : 0);
	if (!hRequest) { WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession); return false; }

	WinHttpAddRequestHeaders(hRequest, L"User-Agent: ARSLANIUS-Update",
		-1L, WINHTTP_ADDREQ_FLAG_ADD);

	if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
		WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
		WinHttpCloseHandle(hRequest);
		WinHttpCloseHandle(hConnect);
		WinHttpCloseHandle(hSession);
		return false;
	}
	if (!WinHttpReceiveResponse(hRequest, NULL)) {
		WinHttpCloseHandle(hRequest);
		WinHttpCloseHandle(hConnect);
		WinHttpCloseHandle(hSession);
		return false;
	}
	DWORD statusCode = 0;
	DWORD size = sizeof(statusCode);
	WinHttpQueryHeaders(hRequest,
		WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
		WINHTTP_HEADER_NAME_BY_INDEX,
		&statusCode, &size, WINHTTP_NO_HEADER_INDEX);
	if (statusCode != 200) {
		WinHttpCloseHandle(hRequest);
		WinHttpCloseHandle(hConnect);
		WinHttpCloseHandle(hSession);
		return false;
	}

	ofstream out(destPath, ios::binary);
	if (!out.is_open()) {
		WinHttpCloseHandle(hRequest);
		WinHttpCloseHandle(hConnect);
		WinHttpCloseHandle(hSession);
		return false;
	}

	DWORD dwSize = 0;
	do {
		DWORD dwDownloaded = 0;
		WinHttpQueryDataAvailable(hRequest, &dwSize);
		if (dwSize == 0) break;
		char* buffer = new char[dwSize];
		if (WinHttpReadData(hRequest, buffer, dwSize, &dwDownloaded)) {
			out.write(buffer, dwDownloaded);
		}
		delete[] buffer;
	} while (dwSize > 0);

	out.close();
	WinHttpCloseHandle(hRequest);
	WinHttpCloseHandle(hConnect);
	WinHttpCloseHandle(hSession);

	return fileExists(destPath);
}

void installapp(string_view app_id) {
	if (app_id == "1") {
		string appPath = programsRoot + "\\Scanner.bat";
		stringstream app_install;
		app_install << "@echo off" << endl;
		app_install << "echo Scanning %cd%..." << endl;
		app_install << "dir /s /b \"%cd%\" > \"%cd%\\scan_%date%.txt\"" << endl;
		app_install << "echo Scan complete. Saved to scan_%date%.txt" << endl;
		app_install << "pause" << endl;
		app_install << "exit /b" << endl;
		writeFile(appPath, app_install.str());
	}
	else if (app_id == "2") {
		string appPath = programsRoot + "\\Notes.bat";
		stringstream app_install;
		app_install << "@echo off" << endl;
		app_install << "set /p txt=Enter text: " << endl;
		app_install << "echo %txt% >> \"%cd%\\notes.txt\"" << endl;
		app_install << "echo Note saved." << endl;
		app_install << "pause" << endl;
		app_install << "exit /b" << endl;
		writeFile(appPath, app_install.str());
	}
	else if (app_id == "3") {
		string appPath = programsRoot + "\\Calc.bat";
		stringstream app_install;
		app_install << "@echo off" << endl;
		app_install << "title Calculator" << endl;
		app_install << "color 2f" << endl;
		app_install << ":start" << endl;
		app_install << "set /p sum=Please enter the question:" << endl;
		app_install << "if \"%sum%\"==\"q\" exit" << endl;
		app_install << "set /a ans=%sum%" << endl;
		app_install << "echo The Answer=%ans%" << endl;
		app_install << "pause" << endl;
		app_install << "cls" << endl;
		app_install << "goto start" << endl;
		writeFile(appPath, app_install.str());
	}
	else {
		cout << "CRITICAL STORE ERROR: Invalid parameter passed!" << endl;
		pause();
		return;
	}
	cout << "Successfully installed." << endl;
	pause();
	return;
}

void check_kernel() {
	vector<string> linesToFind = {
		"SYSTEM =",
		"SYSTEM ADMINISTRATOR ="
	};
	string content;
	LSASS("readSAM", &content, "", "");
	string lowerContent = content;
	transform(lowerContent.begin(), lowerContent.end(), lowerContent.begin(), ::tolower);
	for (const string& searchFor : linesToFind) {
		string lowerSearch = searchFor;
		transform(lowerSearch.begin(), lowerSearch.end(), lowerSearch.begin(), ::tolower);
		if (lowerContent.find(lowerSearch) == string::npos) {
			bsod("8");
		}
	}
}

void SetConsoleWidthOnly(int newWidth) {
	HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	short currentHeight = 40;
	if (isWindowsTerminal()) {
		cout << "\x1b[8;" << currentHeight << ";" << newWidth << "t" << flush;
	}
	else {
		if (!GetConsoleScreenBufferInfo(hOut, &csbi)) return;

		SMALL_RECT rect;
		rect.Left = csbi.srWindow.Left;
		rect.Top = csbi.srWindow.Top;
		rect.Right = csbi.srWindow.Left + (short)newWidth - 1;
		rect.Bottom = csbi.srWindow.Top + currentHeight - 1;
		short bufferHeight = csbi.dwSize.Y;
		if (bufferHeight < currentHeight) {
			bufferHeight = currentHeight;
		}

		COORD newBufferSize = { (short)newWidth, bufferHeight };

		if (newBufferSize.X > csbi.dwSize.X || newBufferSize.Y > csbi.dwSize.Y) {
			COORD maxBuffer = { max(csbi.dwSize.X, newBufferSize.X), max(csbi.dwSize.Y, newBufferSize.Y) };
			SetConsoleScreenBufferSize(hOut, maxBuffer);
			SetConsoleWindowInfo(hOut, TRUE, &rect);
			SetConsoleScreenBufferSize(hOut, newBufferSize);
		}
		else {
			SetConsoleWindowInfo(hOut, TRUE, &rect);
			SetConsoleScreenBufferSize(hOut, newBufferSize);
		}
	}
}

void check_registry() {
	vector<string> linesToFind = {
		"SYSTEM_COLOR=",
		"ADMIN_COLOR=",
		"USER_COLOR=",
		"ENABLE_LUA=",
		"LOCKDOWN=",
		"ENABLE_ANON_LOGIN",
		"ADMIN_USER",
		"SETUP=",
		"REG_VERSION="
	};
	string content = readFile(regPath);
	string lowerContent = content;
	transform(lowerContent.begin(), lowerContent.end(), lowerContent.begin(), ::tolower);
	for (const string& searchFor : linesToFind) {
		string lowerSearch = searchFor;
		transform(lowerSearch.begin(), lowerSearch.end(), lowerSearch.begin(), ::tolower);
		if (lowerContent.find(lowerSearch) != string::npos) {
		}
		else {
			bsod("7");
		}
	}
}
void check_BCD() {
	vector<string> linesToFind = {
		"BOOT_TIMEOUT=",
		"DEFAULT_MODE=",
		"FAST_BOOT=",
		"DRIVER_LOAD_OFF=",
		"BOOT_COUNT=",
		"BOOT_COUNT_SUC="
	};
	string content = readFile(bcdPath);
	string lowerContent = content;
	transform(lowerContent.begin(), lowerContent.end(), lowerContent.begin(), ::tolower);
	for (const string& searchFor : linesToFind) {
		string lowerSearch = searchFor;
		transform(lowerSearch.begin(), lowerSearch.end(), lowerSearch.begin(), ::tolower);
		if (lowerContent.find(lowerSearch) == string::npos) {
			bsod("13");
		}
	}
}

void check_AUTHORITY() {
	string kernel;
	LSASS("readSAM", &kernel, "", "");
	string lowerKernel = kernel;
	transform(lowerKernel.begin(), lowerKernel.end(), lowerKernel.begin(), ::tolower);

	if (lowerKernel.find("baros") != string::npos || lowerKernel.find("kernel") != string::npos || lowerKernel.find("default") != string::npos) {
		bsod("5");
	}
}

void loadRegistry() {
	if (!fileExists(regPath)) return;

	ifstream reg(regPath);
	string line;
	while (getline(reg, line)) {
		size_t sep = line.find('=');
		if (sep == string::npos) continue;
		string key = line.substr(0, sep);
		string value = line.substr(sep + 1);

		if (value.empty()) continue;

		try {
			if (key == "ENABLE_LUA") {
				if (value == "false" || value == "0") {
					enableLua = false;
				}
				else if (value == "true" || value >= "1") {
					enableLua = true;
				}
				else {
					enableLua = enableLua;
				}
			}
			else if (key == "LOCKDOWN") {
				if (value == "false" || value == "0") {
					lockdown = false;
				}
				else if (value == "true" || value >= "1") {
					lockdown = true;
				}
				else {
					lockdown = lockdown;
				}
			}
			else if (key == "ENABLE_ANON_LOGIN") {
				if (value == "false" || value == "0") {
					EnableAnonymousLogin = false;
				}
				else if (value == "true" || value >= "1") {
					EnableAnonymousLogin = true;
				}
				else {
					EnableAnonymousLogin = EnableAnonymousLogin;
				}
			}
			else if (key == "SYSTEM_COLOR") systemColor = value;
			else if (key == "ADMIN_COLOR") adminColor = value;
			else if (key == "USER_COLOR") userColor = value;
			else if (key == "REG_VERSION") REG_VERSION_FOUND = value;
			else if (key == "arslogon!HIDE_USERNAMES") {
				if (value == "false" || value == "0") {
					dontdisplaylastusername = false;
				}
				else if (value == "true" || value >= "1") {
					dontdisplaylastusername = true;
				}
				else {
					dontdisplaylastusername = dontdisplaylastusername;
				}
			}
			else if (key == "ALLOW_MOD_SYS_FILES") {
				if (value == "false" || value == "0") {
					allownanosyschange = false;
				}
				else if (value == "true" || value >= "1") {
					allownanosyschange = true;
				}
				else {
					allownanosyschange = allownanosyschange;
				}
			}
			else if (key == "arslogon!legalcaption") legalnoticecaption = value;
			else if (key == "arslogon!legaltext") legalnoticetext = value;
			else if (key == "SETUP") {
				if (value == "false" || value == "0") {
					setup = false;
				}
				else if (value == "true" || value >= "1") {
					setup = true;
				}
				else {
					setup = setup;
				}
			}
			else if (key == "ADMIN_USER") {
				adminUser = value;
				if (adminUser == "GUEST") adminUser = "";
			}
		}
		catch (...) {
			continue;
		}
	}
}

void register_driver_command(const char* name, CommandHandler handler) {
	string cmd_name = name;
	transform(cmd_name.begin(), cmd_name.end(), cmd_name.begin(), ::tolower);
	driverCommands[cmd_name] = handler;
}

void saveBCD() {
	bcdPath = configRoot + "\\BCD";
	stringstream ss;
	ss << "BOOT_TIMEOUT=" << bootTimeout << endl;
	ss << "DEFAULT_MODE=" << defaultMode << endl;
	ss << "FAST_BOOT=" << fastBoot << endl;
	ss << "LAST_SUCCESSFUL_MODE=" << lastSuccessfulMode << endl;
	ss << "DRIVER_LOAD_OFF=" << DriverloadOFF << endl;
	ss << "BOOT_COUNT=" << bootcount << endl;
	ss << "BOOT_COUNT_SUC=" << successfulboot << endl;
	ss << "LAST_BOOT_SUCCESS=" << getCurrentDateTime() << endl;
	writeFile(bcdPath, ss.str());
}

void Manual() {
	clearScreen();
	cout << "======================================================================================================================" << endl;
	cout << "                                         " << getOSName() << " - USER MANUAL" << endl;
	cout << "======================================================================================================================" << endl;
	cout << endl;
	cout << "[ QUICK START ]" << endl;
	cout << "  1. First run? Press R at BSoD then press 1 [Startup Repair]" << endl;
	cout << "  2. complete OOBE (Out-Of-Box Experience) to create your user account." << endl;
	cout << "  3. Login as your user." << endl;
	cout << "  4. Type help for a list of commands." << endl;
	cout << endl;
	cout << "[ ARSLANIUS BOOT MANAGER ]" << endl;
	cout << "  - Press 1-7 to select mode" << endl;
	cout << "  - Auto-boot in " << bootTimeout << " seconds" << endl;
	cout << endl;
	cout << "[ COMMANDS ]" << endl;
	cout << "  System: help, lock, alias, wu, anonymous, auth, update-install, hibernate, rebootemer or arslogon -emergency reboot, cls, ver, confeditor, whoami, reboot, shutdown, lockmenu [ctrl alt shift], hotreload [ctrl alt k]" << endl;
	cout << "  Files: ls, cd, cat, ren, mkdir, touch, edit, cp, mv, rm, nano" << endl;
	cout << "  Admin: adduser, text_to_sha256, switchtosession0, deluser, passwd, as-var, regedit, bcdedit, bcdboot, sc, reset" << endl;
	cout << "  Network: ping, netstat, ipconfig, tracert, nslookup, arp, route" << endl;
	cout << "  Recovery: backup, backup-restore, restore-point, restore, sfc, events" << endl;
	cout << "  Fun: bsod, Notepad, as-interpreter, godmode, old.calculator, calc, wait_mode, echo, game.bsodrunner" << endl;
	cout << endl;
	cout << "[ RECOVERY ENVIRONMENT ]" << endl;
	cout << "  1 [Startup Repair] - recreates all files" << endl;
	cout << "  4 [Mini cmd] - command line with recovery tools" << endl;
	cout << "  2 or 3 - restore from restore points or backup" << endl;
	cout << "======================================================================================================================" << endl;
	pause();
	bootcount--;
	return;
}

void Update() {
	cout << "If you have files from an older version, place them in the root folder along with the .exe file and press Y." << endl;
	cout << "Y/N: ";
	char c = _getch();
	cout << c << endl;

	if (toupper(c) == 'Y') {
		if (!fileExists(SAMPath)) {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] SAM not found." << endl;
			pause();
			bsod("1");
		}
		bootcount--;
		saveBCD();

		stringstream reg_update;
		reg_update << "SYSTEM_COLOR=0e" << endl;
		reg_update << "ADMIN_COLOR=4f" << endl;
		reg_update << "USER_COLOR=1f" << endl;
		reg_update << "ENABLE_LUA=" << enableLua << endl;
		reg_update << "LOCKDOWN=0" << endl;
		reg_update << "ENABLE_ANON_LOGIN=1" << endl;
		reg_update << "ADMIN_USER=" << adminUser << endl;
		reg_update << "SETUP=0" << endl;
		reg_update << "REG_VERSION=" << REG_VERSION << endl;
		writeFile(regPath, reg_update.str());
	}
	loadBCD();
	loadRegistry();
	return;
}

void ensureDirectories() {
	fs::create_directories(configRoot);
	fs::create_directories(sysServices);
	fs::create_directories(usersRoot);
	fs::create_directories(HomeDefault);
	fs::create_directories(programsRoot);
}

double ParseRegVersion(string_view s) {
	string clean;
	bool hasDot = false;
	for (unsigned char c : s) {
		if (isdigit(c)) {
			clean += c;
		}
		else if (c == '.' && !hasDot) {
			clean += c;
			hasDot = true;
		}
	}
	if (clean.empty() || clean == ".") return 0.0;
	return strtod(clean.c_str(), nullptr);
}

bool IsRegVersionNewer(string_view found, string_view expected) {
	return ParseRegVersion(found) > ParseRegVersion(expected);
}

// =====================================================================
// BSOD SCREENS
// =====================================================================

void bsod_reboot() {
	if (threadSMSSid != NULL) {
		acpiRequest = 5;
		throw SessionEnd{ 5 };
	}
	else recoveryEnv();
}

void RestoreSAM() {
	if (!sam_cache.empty()) LSASS("writeSAM", nullptr, "", sam_cache);
	bsod_reboot();
}

void bsod(string_view code) {
	lastStopCode = code;
	clearScreen();
	thread soundThread([]() { Beep(750, 1710); });
	soundThread.detach();
	writeLog("SYSTEM: A BSoD with error code " + trim(string(code)) + " was triggered.", "CRITICAL");

	if (code == "1a") {
		setColor("17");
		print_slow("*** STOP: 0x00000001a [0xc00000001a, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files", 2);
		cout << endl;
		print_slow("CONFIG_ROOT_NOT_FOUND - The config root is missing.", 2);
		print_slow("Please reinstall or run Startup Repair.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "1") {
		setColor("17");
		print_slow("*** STOP: 0x00000001 [0xc00000001, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\SAM", 2);
		cout << endl;
		print_slow("KERNEL_NOT_FOUND - The SAM is missing.", 2);
		print_slow("Please reinstall or run Startup Repair.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "2") {
		setColor("17");
		print_slow("*** STOP: 0x00000002 [0xc00000002, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\SAM", 2);
		cout << endl;
		print_slow("SYSTEM_ACCOUNT_HASH_MISMATCH - Someone's been playing with SAM in Notepad, huh?", 2);
		print_slow("Please reinstall or run Startup Repair.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** Expected system hash: " + EXPECTED_SYSTEM_HASH, 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "3") {
		setColor("17");
		print_slow("*** STOP: 0x00000003 [0xc00000003, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\REG.cfg", 2);
		cout << endl;
		print_slow("REGISTRY_VERSION_MISMATCH - The version specified in the REG.cfg file is incorrect.", 2);
		cout << endl;
		if (IsRegVersionNewer(REG_VERSION_FOUND, REG_VERSION)) {
			print_slow("Whoa! Slow down, time traveler! We're not on Copper 9 in 3071 yet.", 2);
		}
		else {
			print_slow("Are you running this on a potato from 1993? Update your REG.cfg to continue!", 2);
		}
		cout << endl;
		print_slow("Please update(7) it to continue working.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** Expected version: " + REG_VERSION, 2);
		print_slow("*** Found version: " + REG_VERSION_FOUND, 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "4") {
		setColor("17");
		print_slow("*** STOP: 0x00000004 [0xc00000004, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\REG.cfg", 2);
		cout << endl;
		print_slow("REGISTRY_NOT_FOUND - The REG.cfg is missing.", 2);
		print_slow("Please reinstall or run Startup Repair.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "5") {
		setColor("04");
		print_slow("*** STOP: 0x00000005 [0xc00000005, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\SAM", 2);
		cout << endl;
		print_slow("RESERVED_USERNAME_DETECTED - Security violation!", 2);
		print_slow("Someone tried to create 'BarOS AUTHORITY\\SYSTEM' or 'BarOS\\KERNEL' in SAM.", 2);
		print_slow("That's like printing your own \"100% REAL OFFICIAL\" dollar bill.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** Reserved username found in kernel space.", 2);
		print_slow("*** System halted to prevent unauthorized access.", 2);
		cout << endl;
		print_slow("If you call a support specialist, tell him this information so that he can laugh.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "6") {
		setColor("04");
		print_slow("*** STOP: 0x00000006 [0xc00000006, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\ARSLANIUS.exe", 2);
		cout << endl;
		print_slow("CRITICAL_STRUCTURE_CORRUPTION - Someone decided to use Debugger, ya?", 2);
		print_slow("It didn't work, cheater.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** CRITICAL_STRUCTURE_CORRUPTION", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		Sleep(2000);
		exit(0);
	}
	else if (code == "7") {
		setColor("17");
		print_slow("*** STOP: 0x00000007 [0xc00000007, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\REG.cfg", 2);
		cout << endl;
		print_slow("BAD_SYSTEM_CONFIG_INFO - The registry is missing required entries.", 2);
		print_slow("SYSTEM_COLOR, ADMIN_COLOR, USER_COLOR, ENABLE_LUA, LOCKDOWN, ADMIN_USER, SETUP or REG_VERSION", 2);
		print_slow("is missing. Run update(7) to restore the registry.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** Registry file found but incomplete.", 2);
		print_slow("*** Expected entries: SYSTEM_COLOR, ADMIN_COLOR, USER_COLOR,", 2);
		print_slow("*** ENABLE_LUA, LOCKDOWN, ADMIN_USER, SETUP REG_VERSION", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "8") {
		setColor("17");
		print_slow("*** STOP: 0x00000008 [0xc00000008, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\SAM", 2);
		cout << endl;
		print_slow("KERNEL_INCOMPLETE - The kernel is missing required SYSTEM or ADMINISTRATOR entries.", 2);
		print_slow("Someone deleted important lines from SAM. Probably with Notepad.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** Missing: SYSTEM or SYSTEM ADMINISTRATOR account", 2);
		print_slow("*** Kernel file found but incomplete.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "9") {
		setColor("17");
		print_slow("*** STOP: 0x00000009 [0xc00000009, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\ARSLANIUS.exe", 2);
		cout << endl;
		print_slow("LOGON_ATTACK_DETECTED - Too many failed login attempts.", 2);
		print_slow("A brute force attack may be in progress.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** Failed attempts: 10", 2);
		print_slow("*** System halted to prevent unauthorized access.", 2);
		print_slow("*** Run Recovery Environment to investigate.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "10") {
		setColor("17");
		print_slow("*** STOP: 0x00000010 [0xc00000010, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\SAM", 2);
		cout << endl;
		print_slow("The kernel is full, run startup repair to reset it.", 2);
		print_slow("Looks like someone needed TOO many accounts.", 2);
		print_slow("Run Startup Repair to restore kernel.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		cout << "*** Size: " << fileSize / 1024 << " kilobytes" << endl;
		print_slow("*** Kernel file found but locked.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "11") {
		setColor("17");
		print_slow("*** STOP: 0x00000011 [0xc00000011, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\REG.cfg", 2);
		cout << endl;
		print_slow("The registry is full, run startup repair to reset it.", 2);
		print_slow("Looks like someone filled the registry with all sorts of junk, huh?", 2);
		print_slow("Run Startup Repair to restore registry.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		cout << "*** Size: " << fileSize / 1024 << " kilobytes" << endl;
		print_slow("*** REG file found but locked.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "12") {
		setColor("17");
		print_slow("*** STOP: 0x00000012 [0xc00000012, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\system.log", 2);
		cout << endl;
		print_slow("LOG_OVERFLOW - The system log is full of shit.", 2);
		print_slow("Someone's been writing a novel in system.log.", 2);
		print_slow("150 KB is the limit. Run Startup Repair to clear the log.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		cout << "*** Size: " << fileSize / 1024 << " kilobytes" << endl;
		print_slow("*** Log file found but locked due to size limit.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "13") {
		setColor("17");
		print_slow("*** STOP: 0x00000013 [0xc00000013, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\BCD", 2);
		cout << endl;
		print_slow("BCD_CORRUPTED - The BCD is missing required entries.", 2);
		print_slow("DEFAULT_MODE, BOOT_TIMEOUT, FAST_BOOT or DRIVER_LOAD_OFF is missing.", 2);
		print_slow("Run update(7) to restore the BCD.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** BCD file found but incomplete.", 2);
		print_slow("*** Expected entries: BOOT_TIMEOUT, DEFAULT_MODE, FAST_BOOT, DRIVER_LOAD_OFF", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "14") {
		setColor("17");
		print_slow("*** STOP: 0x00000014 [0xc00000014, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\BCD", 2);
		cout << endl;
		print_slow("BCD_NOT_FOUND - The BCD is missing.", 2);
		print_slow("Please reinstall or run Startup Repair.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "15") {
		setColor("17");
		print_slow("*** STOP: 0x00000015 [0xc00000015, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\Drivers", 2);
		cout << endl;
		print_slow("DRIVER_CRITICAL_FAILURE - A critical driver returned BAROS_CRITICAL (2).", 2);
		print_slow("Set DRIVER_LOAD_OFF=1 in BCD to disable all drivers.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "16") {
		setColor("04");
		print_slow("*** STOP: 0x00000016 [0xc00000016, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\ARSLANIUS.exe", 2);
		cout << endl;
		print_slow("CRITICAL_KERNEL_ERROR - A serious problem has occurred and ARSLANIUS has stopped working.", 2);
		print_slow("Try updating the program to the latest version or, conversely, reverting to the old one.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "18") {
		setColor("17");
		print_slow("*** STOP: 0x00000018 [0xc00000018, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\SAM", 2);
		cout << endl;
		print_slow("RESUME_USER_NOT_FOUND - Hibernation user not found; please contact your SYSTEM ADMINISTRATOR", 2);
		print_slow("for assistance with creating and/or restoring the account.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** User: " + currentUser, 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "19") {
		setColor("17");
		print_slow("*** STOP: 0x00000019 [0xc00000019, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\Settings And System Files\\SAM", 2);
		cout << endl;
		print_slow("SAM_DOES_NOT_MATCH_CACHE — someone decided to modify the SAM without LSASS's involvement, right?", 2);
		print_slow("It's very bad, but the SAM will be restored automatically, and all changes will be reset.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** SAM doesn't match the memory.", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		RestoreSAM();
	}
	else if (code == "DIED") {
		setColor("17");
		print_slow("*** STOP: CRITICAL_PROCESS_DIED [0xc00000000, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("*** File: \\ARSLANIUS.exe", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** Critical process died", 2);
		cout << endl;
		print_slow("If this is the first time you've seen this error, restart the system.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else if (code == "666") {
		setColor("17");
		print_slow("*** STOP: 0xDEADBEEF [0x00000666, 0x00000000, 0x00000000, 0x00000000]", 2);
		cout << endl;
		print_slow("MANUAL_CRASH - You typed 'bsod' and now you're here. Surprised? You shouldn't be.", 2);
		print_slow("This error was intentionally triggered by the 'bsod' command.", 2);
		print_slow("No real damage was done. Just reboot and continue.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** Crash initiated by user: " + currentUser, 2);
		print_slow("*** Stop code: 0xTeam_by_" + currentUser, 2);
		print_slow("*** Next time try 'help' instead. Or don't. I'm not your mom.", 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		bsod_reboot();
	}
	else {
		lastStopCode = "1225";
		setColor("08");
		print_slow("*** STOP: 0x00001225a [0x0010010, 0x00100000, 0x10111001, 0x00000000a]", 2);
		cout << endl;
		print_slow("UNKNOWN_ERROR - Something went wrong and ARSLANIUS crashed,", 2);
		print_slow("perhaps the bsod environment variable wasn't defined due to a serious problem,", 2);
		print_slow("replace the main ARSLANIUS file with the original one.", 2);
		cout << endl;
		print_slow("Technical information:", 2);
		print_slow("*** UNKNOWN_ERROR", 2);
		print_slow("*** Stop code: 0x00001225a", 2);
		print_slow("*** Last User: " + currentUser, 2);
		print_slow("*** Uptime: " + getUptime(), 2);
		print_slow("*** Build: " + currentBuild, 2);
		print_slow("*** Version Kernel: " + VersionBarOSkrnl, 2);
		cout << endl;
		print_slow("For support, visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/issues", 2);
		BarOSkrnl("dump");
		pause();
		exit(1);
	}
}

// =====================================================================
// BOOT MENU
// =====================================================================

void check_all() {
	if (!fileExists(SAMPath)) {
		bsod("1");
	};
	if (!fileExists(regPath)) {
		bsod("4");
	};
	check_registry();
	if (REG_VERSION_FOUND != REG_VERSION) {
		bsod("3");
	}
	check_AUTHORITY();
	check_kernel();
	string kernel_hash_check;
	LSASS("readSAM", &kernel_hash_check, "", "");
	if (kernel_hash_check.find("SYSTEM = " + EXPECTED_SYSTEM_HASH) == string::npos) bsod("2");
}

void bootMenu() {
	BarOSkrnl("loading");
	bootcount++;
	acpiRequest = 0;
	diagnostic = 0;
	safeMode = 0;
	earlycons = 0;
	requestFromResume = 0;
	if (setup) {
		bool oobe_done = 0;
		while (!oobe_done) {
			setColor("1f");
			cout << "======================================================================================================================" << endl;
			cout << "                                                        " << getOSName() << endl;
			cout << "                                                  Copyright (C) 2026 Armsoup" << endl;
			cout << "======================================================================================================================" << endl;
			cout << endl;
			cout << "This program is FREE SOFTWARE under the GNU AGPL - 3.0 license." << endl;
			cout << endl;
			cout << "You MAY:" << endl;
			cout << " -Use it for any purpose" << endl;
			cout << " -Modify it" << endl;
			cout << " -Distribute it" << endl;
			cout << endl;
			cout << "You MUST:" << endl;
			cout << " -Keep the original copyright notice((C) Armsoup)" << endl;
			cout << " -Disclose ALL source code(including your changes)" << endl;
			cout << " -License your modified version under AGPL - 3.0 as well" << endl;
			cout << endl;
			cout << "======================================================================================================================" << endl;
			cout << "!WARNING!" << endl;
			cout << "If you remove the copyright notice, rename the project, or try to hide its origin:" << endl;
			cout << " -Your license is automatically TERMINATED" << endl;
			cout << " -You are violating DMCA(17 U.S.C.§ 1202)" << endl;
			cout << " -The author(I'm, Armsoup) has the right to sue you" << endl;
			cout << " -Maximum statutory damages: up to $150, 000 per work" << endl;
			cout << "In simple terms: STEAL MY CODE, REMOVE MY NAME = YOU'RE F***ED." << endl;
			cout << endl;
			cout << "Full license: https://www.gnu.org/licenses/agpl-3.0.html" << endl;
			cout << "or: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus?tab=AGPL-3.0-1-ov-file" << endl;
			cout << "Type 'license' on command line to view this again" << endl;
			cout << "======================================================================================================================" << endl;
			cout << "You Agree?: ";
			char choice_license = _getch();
			choice_license = tolower(choice_license);
			cout << choice_license << endl;
			if (choice_license == 'n') exit(1);
			if (choice_license != 'y') continue;
			clearScreen();
			cout << "Welcome to OOBE " << getOSName() << "! Do you want to start?" << endl;
			cout << "Y/N: ";
			char choice = _getch();
			choice = tolower(choice);
			cout << choice << endl;
			if (choice == 'n') exit(1);
			if (choice != 'y') continue;
			cout << "Preparing ARSLANIUS..." << endl;
			Sleep(2000);
			PlaySound(MAKEINTRESOURCE(IDR_WAVE1), GetModuleHandle(NULL), SND_RESOURCE | SND_ASYNC | SND_LOOP);
			clearScreen();
			cout << "Type your Username: ";
			string nu, np;
			getline(cin, nu);
			nu = trim(nu);
			if (nu == "SYSTEM" || nu == "BarOS AUTHORITY\\SYSTEM" || nu == "SYSTEM ADMINISTRATOR" || nu.find("LogonAuthorityUser") != string::npos || nu == "Default") {
				cout << "[ ERROR ] Reserved username." << endl;
				return;
			}
			string user_exists;
			LSASS("readSAM", &user_exists, "", "");
			if (user_exists.find(nu + " =") != string::npos) {
				cout << "[ ERROR ] User already exists." << endl;
				return;
			}
			cout << "Password (can be left blank): ";
			char ch;
			while ((ch = _getch()) != '\r') {
				if (ch == '\b') {
					if (!np.empty()) {
						np.pop_back();
						cout << "\b \b";
					}
				}
				else {
					np += ch;
					cout << '*';
				}
			}
			cout << endl;

			string hash = calculateHash(np);
			LSASS("appendSAM", nullptr, "", nu + " = " + hash + "\n");
			if (!dirExists(HomeDefault)) {
				string Path = HomeDefault + "\\USER_DATA\\BAROS_USER_DATA.sys";
				fs::create_directories(HomeDefault + "\\USER_DATA");
				stringstream ss;
				ss << "LOGOUT_TIMEOUT=60" << endl;
				ss << "USER_DEFAULT_HOME=" << endl;
				ss << "COLOR=" << color_user << endl;
				ss << "ENABLE_AUTORUN=1" << endl;
				writeFile(Path, ss.str());
			}
			fs::create_directories(usersRoot + "\\" + nu);
			fs::copy(HomeDefault, usersRoot + "\\" + nu, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
			cout << "[ OK ] User created." << endl;
			pause();
			stringstream reg;
			reg << "SYSTEM_COLOR=0e" << endl;
			reg << "ADMIN_COLOR=4f" << endl;
			reg << "USER_COLOR=1f" << endl;
			reg << "ENABLE_LUA=1" << endl;
			reg << "LOCKDOWN=0" << endl;
			reg << "ENABLE_ANON_LOGIN=1" << endl;
			reg << "ADMIN_USER=" << nu << endl;
			reg << "SETUP=0" << endl;
			reg << "REG_VERSION=" << REG_VERSION << endl;
			writeFile(regPath, reg.str());
			loadRegistry();
			clearScreen();
			cout << "[ OK ] Everything is ready to go." << endl;
			pause();
			PlaySound(NULL, NULL, 0);
			oobe_done = 1;
		}
	}
	while (true) {
		if (fileExists(configRoot + "\\hibernate.sys")) {
			clearScreen();
			setColor("0f");
			cout << "Do you want to resume from hibernate.sys?" << endl;
			cout << "Y/N: ";
			char choice = _getch();
			choice = tolower(choice);
			cout << choice << endl;

			switch (choice) {
			case 'y': {
				BarOSkrnl("resume");
				break;
			}
			}
		}

		if (!recoveryRequest) {
			clearScreen();
			setColor("0f");
			rec = 0;
			cout << "======================================================================================================================" << endl;
			cout << "                                                 ARSLANIUS BOOT MANAGER" << endl;
			cout << "======================================================================================================================" << endl;
			if (lastSuccessfulMode != 0) {
				cout << "  Last Known Good Configuration [Mode " << lastSuccessfulMode << "]" << endl;
			}
			cout << "  1. Start ARSLANIUS Normally" << endl;
			cout << "  2. Safe Mode [No Services / No Autorun]" << endl;
			cout << "  3. Recovery Environment" << endl;
			cout << "  4. Diagnostic Mode LOCAL" << endl;
			cout << "  5. Diagnostic Mode NETWORK" << endl;
			cout << "----------------------------------------------------------------------------------------------------------------------" << endl;
			cout << "  Auto-boot in " << bootTimeout << " seconds..." << endl;
			cout << "  Press 6 for Manual" << endl;
			cout << "  Press 7 for update from old version" << endl;
			cout << "======================================================================================================================" << endl;

			// Simple timed input
			cout << "Select option (1-7): ";

			// Simulate auto-boot with sleep
			DWORD64 startTime = GetTickCount64();
			bool keyPressed = false;
			char choice = defaultMode; // default

			while (GetTickCount64() - startTime < (DWORD64)(bootTimeout * 1000)) {
				if (_kbhit()) {
					choice = _getch();
					keyPressed = true;
					break;
				}
				Sleep(100);
			}

			if (!keyPressed) {
				choice = '0' + defaultMode;
			}
			cout << choice << endl;

			if (choice == '1') bootChoice = 1;
			else if (choice == '2') bootChoice = 2;
			else if (choice == '3') bootChoice = 3;
			else if (choice == '4') bootChoice = 4;
			else if (choice == '5') bootChoice = 5;
			else if (choice == '6') { Manual(); continue; }
			else if (choice == '7') { Update(); continue; }
			else bootChoice = defaultMode;

			if (!fileExists(bcdPath)) {
				bsod("14");
			};
			check_BCD();
		}
		saveBCD();
		loadBCD();

		if (bootChoice == 3) {
			recoveryRequest = 1;
			bootChoice = 1;
		}
		if (recoveryRequest) bootChoice = 1;
		if (bootChoice == 1) normalBoot();
		else if (bootChoice == 2) safeModeBoot();
		else if (bootChoice == 4) diagnosticMode(1);
		else if (bootChoice == 5) diagnosticMode(2);
		return;
	}
}

void normalBoot() {
	bool isRepair = (!recoveryRequest && (bootcount - successfulboot > 3));

	if (isRepair) {
		writeLog("SYSTEM: Automatic recovery started", "INFO");
	}
	else if (!recoveryRequest) {
		if (!dirExists(configRoot)) {
			bsod("1a");
			return;
		}
		if (!fileExists(bcdPath)) {
			bsod("14");  // BCD not found
			return;
		}
	}

	const string frames[] = {
		"|             |",
		"|.            |",
		"|..           |",
		"|...          |",
		"| ...         |",
		"|  ...        |",
		"|   ...       |",
		"|    ...      |",
		"|     ...     |",
		"|      ...    |",
		"|       ...   |",
		"|        ...  |",
		"|         ... |",
		"|          ...|",
		"|           ..|",
		"|            .|"
	};
	const int frameCount = 16;

	int totalTicks = isRepair ? (frameCount * 6) : (recoveryRequest ? (frameCount * 4) : 20);

	setColor("0f");
	clearScreen();

	for (int i = 0; i < totalTicks; i++) {
		string frame;
		HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
		SetConsoleCursorPosition(hConsole, COORD{ 0, 0 });
		if (!recoveryRequest) {
			frame += "======================================================================================================================  \n";
			frame += "                                                 ARSLANIUS BOOT MANAGER  \n";
			frame += "======================================================================================================================  \n";
			frame += "                                                  Loading " + getOSName() + "  \n\n";
			frame += "         Build: " + currentBuild + "  \n";
			frame += "         Kernel: BarOS " + VersionBarOSkrnl + "  \n";
			frame += "         (C) Armsoup 2026  \n\n";
		}
		else {
			frame += "  \n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n";
		}
		frame += "                                                     _____________  \n";
		frame += "                                                    " + frames[i % frameCount] + "  \n";
		frame += "                                                     -------------  \n";
		if (recoveryRequest) {
			frame += "  \n";
			frame += "                                                     (C) Armsoup 2026  \n";
		}

		if (isRepair) {
			frame += "  \n";
			if (i < frameCount * 2) {
				frame += "                                            Preparing Automatic Repair...  \n";
			}
			else {
				frame += "                                                 Diagnosing your PC...                       \n";
			}
		}

		cout << frame << flush;
		Sleep(230);
	}

	if (isRepair) {
		AutoRepair();
		return;
	}
	if (recoveryRequest) {
		recoveryRequest = 0;
		recoveryEnv();
	}
	successfulboot++;
	SMSS();
}

void safeModeBoot() {
	clearScreen();
	setColor("0f");
	acpiRequest = 0;
	safeMode = 1;
	cout << "======================================================================================================================" << endl;
	cout << "                                                 ARSLANIUS BOOT MANAGER" << endl;
	cout << "======================================================================================================================" << endl;
	Sleep(2000);

	if (!dirExists(configRoot)) {
		cout << "..." << endl;
		Sleep(5000);
		bsod("1a");
	}
	if (!fileExists(bcdPath)) {
		PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
		cout << "[ ERROR ] BCD not found" << endl;
		Sleep(3000);
		return;
	}

	cout << "Loaded: \\Settings And System Files\\BCD" << endl;
	if (fileExists(SAMPath)) cout << "Loaded: \\Settings And System Files\\SAM" << endl;
	Sleep(1000);
	if (fileExists(regPath)) cout << "Loaded: \\Settings And System Files\\REG.cfg" << endl;
	Sleep(1000);
	if (dirExists(sysProf)) cout << "Loaded: \\Settings And System Files\\systemprofile" << endl;
	Sleep(1000);
	cout << endl << "[ INFO ] Safe Mode enabled." << endl;
	Sleep(1000);

	successfulboot++;
	SMSS();
}

void diagnosticMode(int mode) {
	acpiRequest = 0;
	diagnostic = mode;
	safeMode = 0;
	rec = 0;
	earlycons = 0;

	if (mode == 1) currentUser = "BarOS SERVICE\\SysPulse";
	else if (mode == 2) currentUser = "BarOS SERVICE\\NetMonitor";
	LSASS("CreateTokenNoPass", nullptr, currentUser, "");

	successfulboot++;
	SMSS();
}

// =====================================================================
// RECOVERY ENVIRONMENT & AUTO-REPAIR
// =====================================================================
void AutoRepair() {
	acpiRequest = 0;
	rec = 1;
	diagnostic = 0;
	safeMode = 0;
	earlycons = 0;
	successfulboot = bootcount;
	while (true) {
		bool hasError = 0;

		clearScreen();
		setColor("3f");
		if (!fileExists(SAMPath) || !fileExists(regPath) || !fileExists(bcdPath)) hasError = 1;
		if (hasError) {
			writeLog("Automatic repair found a problem.", "INFO");
			cout << "A potential problem has been found." << endl;
			cout << "Your data will be erased after the restore." << endl;
			cout << "Select an option:" << endl;
			cout << " [1] Repair and erase data." << endl;
			cout << " [2] Additional options" << endl;
			cout << "Select option (1/2): ";
			char choice = _getch();
			cout << choice << endl;

			switch (choice) {
			case '1': startupRepair(); return;
			case '2': recoveryEnv(); return;
			default: continue;
			}
		}
		else {
			writeLog("Automatic repair couldn't find the problem.", "INFO");
			cout << "Automatic repair couldn't determine the cause of the error; the computer may have been started incorrectly." << endl;
			cout << "Try restarting it." << endl;
			cout << " [1] Restart the computer" << endl;
			cout << " [2] Additional options" << endl;
			cout << "Select option (1/2): ";
			char choice = _getch();
			cout << choice << endl;

			switch (choice) {
			case '1': saveBCD(); acpiRequest = 2; BarOSkrnl("ACPI"); return;
			case '2': recoveryEnv(); return;
			default: continue;
			}
		}
	}
}

void recoveryEnv() {
	if (threadSMSSid != NULL) {
		acpiRequest = 5;
		throw SessionEnd{ 5 };
	}
	acpiRequest = 0;
	rec = 1;
	diagnostic = 0;
	safeMode = 0;
	earlycons = 0;
	successfulboot = bootcount;

	while (true) {
		clearScreen();
		setColor("1f");
		cout << "======================================================================================================================" << endl;
		cout << "                                             ARSLANIUS RECOVERY ENVIRONMENT" << endl;
		cout << "======================================================================================================================" << endl;
		cout << endl;
		cout << "  [1] Startup Repair        - Fix kernel/registry" << endl;
		cout << "  [2] System Restore        - Go to restore points" << endl;
		cout << "  [3] System Image Recovery - Restore from backup" << endl;
		cout << "  [4] Command Line          - Mini cmd" << endl;
		cout << "  [5] Memory Diagnostic     - Check system memory" << endl;
		cout << "  [6] Return to boot menu" << endl;
		cout << endl;
		cout << "======================================================================================================================" << endl;
		cout << "Select option (1-6): ";

		char choice = _getch();
		cout << choice << endl;

		switch (choice) {
		case '1': startupRepair(); break;
		case '2': restoreMenu(); break;
		case '3': imageRecovery(); break;
		case '4':
			rec = 1;
			LSASS("CreateTokenNoPass", nullptr, "BarOS SERVICE\\TrustedInstaller", "");
			SMSS();
			return;
		case '5': memoryDiag(); break;
		case '6': bootMenu(); return;
		default: continue;
		}
	}
}

void startupRepair() {
	cout << endl << "[ WAIT ] Running Startup Repair..." << endl;

	ensureDirectories();

	// Create SAM
	stringstream kernel;
	kernel << "SYSTEM = " << EXPECTED_SYSTEM_HASH << endl;
	kernel << "SYSTEM ADMINISTRATOR = " << EXPECTED_ADMIN_HASH << endl;
	LSASS("writeSAM", nullptr, "", kernel.str());

	// Create BCD
	saveBCD();

	// Create REG.cfg
	stringstream reg;
	reg << "SYSTEM_COLOR=0e" << endl;
	reg << "ADMIN_COLOR=4f" << endl;
	reg << "USER_COLOR=1f" << endl;
	reg << "ENABLE_LUA=1" << endl;
	reg << "LOCKDOWN=1" << endl;
	reg << "ENABLE_ANON_LOGIN=1" << endl;
	reg << "ADMIN_USER=" << endl;
	reg << "SETUP=1" << endl;
	reg << "REG_VERSION=" << REG_VERSION << endl;
	writeFile(regPath, reg.str());

	// Create Default Profile
	string Path = HomeDefault + "\\USER_DATA\\BAROS_USER_DATA.sys";
	fs::create_directories(HomeDefault + "\\USER_DATA");
	stringstream ss;
	ss << "LOGOUT_TIMEOUT=60" << endl;
	ss << "USER_DEFAULT_HOME=" << endl;
	ss << "COLOR=" << color_user << endl;
	ss << "ENABLE_AUTORUN=1" << endl;
	writeFile(Path, ss.str());

	writeLog("KERNEL_RESTORED_BY_RECOVERY", "INFO");

	cout << "[ OK ] Startup Repair completed." << endl;
	pause();
}

void restoreMenu() {
	if (!dirExists(restoreRoot)) {
		PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
		cout << "[ ERROR ] No restore points directory." << endl;
		pause();
		return;
	}

	cout << "Available restore points:" << endl;
	// List directories
	LSASS("CreateTokenNoPass", nullptr, "BarOS AUTHORITY\\SYSTEM", ":)");
	CurrentPath = restoreRoot;
	core("ls");
	Token.sid.clear();
	Token.privilege = PRIV_NONE;
	CurrentPath = sysProf;

	cout << endl << "Enter restore point name (or 0 for exit): ";
	string rpSel;
	cin >> rpSel;
	cin.ignore();

	if (rpSel == "0") return;

	string rpPath = restoreRoot + "\\" + rpSel;
	if (!dirExists(rpPath) || !fileExists(rpPath + "\\SAM")) {
		PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
		cout << "[ ERROR ] Invalid restore point." << endl;
		pause();
		return;
	}

	fs::copy_file(rpPath + "\\SAM", SAMPath, fs::copy_options::overwrite_existing);
	fs::copy_file(rpPath + "\\REG.cfg", regPath, fs::copy_options::overwrite_existing);
	fs::copy_file(rpPath + "\\system.log", logPath, fs::copy_options::overwrite_existing);

	writeLog("RESTORE_APPLIED_FROM_RECOVERY: " + rpSel, "INFO");

	LSASS("Reload", nullptr, "", "");

	cout << "[ OK ] System restored from " << rpSel << "." << endl;
	pause();
}

void imageRecovery() {
	cout << endl << "===== SYSTEM IMAGE RECOVERY =====" << endl;
	cout << endl;

	string backupPath = rootPath + "\\Backup";
	if (dirExists(backupPath)) {
		cout << "[ FOUND ] Backup directory detected." << endl;
	}
	else {
		PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
		cout << "[ ERROR ] No backup image found." << endl;
		pause();
		return;
	}

	cout << "Restore from backup? (Y/N): ";
	char confirm;
	cin >> confirm;
	cin.ignore();

	if (toupper(confirm) != 'Y') return;

	cout << "[ WAIT ] Restoring system image..." << endl;

	// Simple copy (recursive copy would need more code)
	string cmd = "xcopy /e /y \"" + backupPath + "\\*\" \"" + rootPath + "\\\"";
	system(cmd.c_str());

	writeLog("IMAGE_RESTORE_EXECUTED", "INFO");

	LSASS("Reload", nullptr, "", "");

	cout << "[ OK ] System image restored." << endl;
	pause();
}

void memoryDiag() {
	clearScreen();
	setColor("1f");
	cout << "======================================================================================================================" << endl;
	cout << "                                             ARSLANIUS MEMORY DIAGNOSTIC" << endl;
	cout << "======================================================================================================================" << endl;
	cout << endl << "Checking for memory problems..." << endl << endl;

	int total = 0;
	for (int i = 1; i <= 10; i++) {
		total += 64;
		cout << "Progress: " << (i * 10) << "% complete..." << endl;
		Sleep(1000);
	}

	cout << endl;
	cout << "[ PASS ] Memory test complete. No errors detected." << endl;
	cout << "Total memory simulated: " << total << " MB" << endl;
	cout << "Status: Healthy" << endl;
	pause();
}

// =====================================================================
// LOGON SCREEN
// =====================================================================

static void startRR3L() {
	g_samViolation = 0;
	requestFromResume = 1;
	rec = 0;
	diagnostic = 0;
	recoveryRequest = 0;
	earlycons = 0;
	acpiRequest = 0;
	SMSS();
}

void ResumeRing3() {
	string p_in;
	if (currentUser == "BarOS AUTHORITY\\LogonAuthorityUser" || currentUser == "BarOS\\KERNEL" || currentUser == "KERNEL") {
		fs::remove(configRoot + "\\hibernate.sys");
		requestFromResume = 0;
		logonScreen();
		return;
	}

	if (currentUser == "BarOS SERVICE\\TrustedInstaller" ||
		currentUser == "BarOS SERVICE\\SysPulse" ||
		currentUser == "BarOS SERVICE\\NetMonitor") {
		fs::remove(configRoot + "\\hibernate.sys");
		LSASS("CreateTokenNoPass", nullptr, currentUser, "");
		interfaceScreen();
	}
	if (currentUser == "BarOS AUTHORITY\\SYSTEM") currentUser = "SYSTEM";
	if (!trim(legalnoticecaption).empty() && !trim(legalnoticetext).empty()) {
		clearScreen();
		cout << "\n\n\n\n\n\n\n\n\n\n";

		for (string s : { legalnoticecaption, legalnoticetext }) {
			for (size_t i = 0, p, len; i < s.size(); i = p + 1) {
				for (p = i, len = 0; p < s.size() && len < 90; ++p)
					if ((s[p] & 0xC0) != 0x80) ++len;

				size_t sp = s.rfind(' ', p);
				if (p < s.size() && sp != string::npos && sp > i) p = sp;
				cout << string(19, ' ') << s.substr(i, p - i) << endl;
			}
		}
		cout << endl;
		pause();
	}
	setColor("5b");
	bool exitLogon = 0;
	while (!exitLogon) {
		while (true) {
			clearScreen();
			p_in.clear();
			SuccessAuth = 0;
			if (LSASS("CheckPassNoLog", nullptr, currentUser, "") == SUCCESS_CHECK_PASSWORD) {
				arslogon("authorization", currentUser, "");
				if (SuccessAuth) exitLogon = 1;
				else arsinit("shutdown");
				break;
			}
			cout << "Enter password for " << currentUser << ": ";
			// Hide password input
			char ch;
			while ((ch = _getch()) != '\r') {
				if (ch == '\b') {
					if (!p_in.empty()) {
						p_in.pop_back();
						cout << "\b \b";
					}
				}
				else {
					p_in += ch;
					cout << '*';
				}
			}
			cout << endl;
			requestFromResume = 1;
			arslogon("authorization", currentUser, p_in);
			if (!requestFromResume) {
				if (SuccessAuth) exitLogon = 1;
			}
			break;
		}
	}
	return;
}

void logonScreen() {
	string u_in, p_in;
	if (!trim(legalnoticecaption).empty() && !trim(legalnoticetext).empty()) {
		clearScreen();
		cout << "\n\n\n\n\n\n\n\n\n\n";

		for (string s : { legalnoticecaption, legalnoticetext }) {
			for (size_t i = 0, p, len; i < s.size(); i = p + 1) {
				for (p = i, len = 0; p < s.size() && len < 90; ++p)
					if ((s[p] & 0xC0) != 0x80) ++len;

				size_t sp = s.rfind(' ', p);
				if (p < s.size() && sp != string::npos && sp > i) p = sp;
				cout << string(19, ' ') << s.substr(i, p - i) << endl;
			}
		}
		cout << endl;
		pause();
	}
	while (true) {
		currentUser = "BarOS AUTHORITY\\LogonAuthorityUser";
		if (!dirExists(HomeDefault)) {
			string Path = HomeDefault + "\\USER_DATA\\BAROS_USER_DATA.sys";
			fs::create_directories(HomeDefault + "\\USER_DATA");
			stringstream ss;
			ss << "LOGOUT_TIMEOUT=60" << endl;
			ss << "USER_DEFAULT_HOME=" << endl;
			ss << "COLOR=" << endl;
			ss << "ENABLE_AUTORUN=1" << endl;
			writeFile(Path, ss.str());
		}
		LSASS("CreateTokenNoPass", nullptr, currentUser, "");
		CurrentPath = HomeDefault;
		SetCurrentDirectoryA(HomeDefault.c_str());
		acpiRequest = 0;
		vector<string> users;
		int selected = 3;
		if (!dontdisplaylastusername) {
			users.push_back("Shutdown");
			users.push_back("Reboot");
			users.push_back("Rebootemer");

			if (fileExists(SAMPath)) {
				string kernel;
				LSASS("readSAM", &kernel, "", "");
				istringstream iss(kernel);
				string line;
				while (getline(iss, line)) {
					line = trim(line);
					if (line.empty()) continue;
					size_t eqPos = line.find('=');
					if (eqPos != string::npos) {
						string username = trim(line.substr(0, eqPos));
						if (!username.empty() && username != "SYSTEM" && username != "SYSTEM ADMINISTRATOR") {
							users.push_back(username);
						}
					}
				}
				users.insert(users.begin(), "SYSTEM ADMINISTRATOR");
				users.insert(users.begin(), "SYSTEM");
			}

			if (selected >= (int)users.size()) selected = 0;
		}
		else {
			users.push_back("Shutdown");
			users.push_back("Reboot");
			users.push_back("Rebootemer");
			users.push_back("OtherUser");
			selected = 0;
		}

		clearScreen();
		setColor("5b");
		SuccessAuth = 0;

		cout << "======================================================================================================================" << endl;
		cout << "                                              " << getOSName() << " LOGON" << endl;
		cout << "======================================================================================================================" << endl;
		cout << "  Use UP/DOWN arrows to select, ENTER to confirm, ESC for Shutdown" << endl;
		cout << "----------------------------------------------------------------------------------------------------------------------" << endl;
		cout << endl;
		int listStartY = 6;
		for (int i = 0; i < (int)users.size(); i++) {
			cout << "    ";
			if (users[i] == "Shutdown") {
				cout << "[SHUTDOWN] Turn off ARSLANIUS" << endl;
			}
			else if (users[i] == "Reboot") {
				cout << "[REBOOT] Restart ARSLANIUS" << endl;
			}
			else if (users[i] == "Rebootemer") {
				cout << "[EMERGENCY REBOOT] Force restart ARSLANIUS" << endl;
			}
			else if (users[i] == "SYSTEM") {
				cout << "BarOS AUTHORITY\\SYSTEM (System Account)" << endl;
			}
			else if (users[i] == "SYSTEM ADMINISTRATOR") {
				cout << "SYSTEM ADMINISTRATOR (Administrator)" << endl;
			}
			else if (users[i] == "OtherUser") {
				cout << "Other User" << endl;
			}
			else {
				cout << users[i] << endl;
			}
		}

		cout << endl;
		cout << "----------------------------------------------------------------------------------------------------------------------" << endl;
		cout << "  Attempts: " << loginAttempts << " / " << MAX_LOGIN_ATTEMPTS << endl;
		cout << "======================================================================================================================" << endl;

		HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
		CONSOLE_SCREEN_BUFFER_INFO csbi;
		GetConsoleScreenBufferInfo(hConsole, &csbi);

		auto setArrow = [&](int pos, bool active) {
			COORD coord;
			coord.X = 0;
			coord.Y = listStartY + pos;
			SetConsoleCursorPosition(hConsole, coord);
			if (active) {
				SetConsoleTextAttribute(hConsole, 0x5F);
				cout << "  > ";
			}
			else {
				SetConsoleTextAttribute(hConsole, 0x5B);
				cout << "    ";
			}
			SetConsoleTextAttribute(hConsole, 0x5B);
			};
		setArrow(selected, true);

		bool exitLogon = 0;
		while (!exitLogon) {
			int key = _getch();

			if (key == 224) {
				key = _getch();
				int oldSelected = selected;

				if (key == 72) {
					selected--;
					if (selected < 0) selected = (int)users.size() - 1;
				}
				else if (key == 80) {
					selected++;
					if (selected >= (int)users.size()) selected = 0;
				}
				if (selected != oldSelected) {
					setArrow(oldSelected, false);
					setArrow(selected, true);
				}
			}
			else if (key == 13) {  // Enter
				u_in = users[selected];

				if (u_in == "Shutdown") {
					writeLog("SHUTDOWN_FROM_LOGON", "INFO");
					arsinit("shutdown");
					return;
				}
				if (u_in == "Reboot") {
					writeLog("REBOOT_FROM_LOGON", "INFO");
					arsinit("reboot");
					return;
				}
				if (u_in == "Rebootemer") {
					writeLog("EMERGENCY_REBOOT_FROM_LOGON", "WARNING");
					arslogon("emergency_reboot", "", "");
					return;
				}

				COORD promptCoord;
				promptCoord.X = 0;
				promptCoord.Y = listStartY + (int)users.size() + 4;
				SetConsoleCursorPosition(hConsole, promptCoord);

				if (u_in == "OtherUser") {
					cout << "Username: ";
					getline(cin, u_in);
					u_in = trim(u_in);
				}

				failFile = sysServices + "\\fail_" + u_in + ".cnt";
				if (fileExists(failFile)) {
					ifstream f(failFile);
					f >> loginAttempts;
				}

				if (loginAttempts >= MAX_LOGIN_ATTEMPTS) {
					bsod("9");
					return;
				}
				SuccessAuth = 0;

				if (LSASS("CheckPassNoLog", nullptr, u_in, "") == SUCCESS_CHECK_PASSWORD) {
					p_in = "";
					arslogon("authorization", u_in, p_in);
					if (SuccessAuth) return;
					break;
				}

				cout << "Password for " << u_in << ": ";
				char ch;
				p_in = "";
				while ((ch = _getch()) != '\r') {
					if (ch == '\b') {
						if (!p_in.empty()) {
							p_in.pop_back();
							cout << "\b \b";
						}
					}
					else {
						p_in += ch;
						cout << '*';
					}
				}
				cout << endl;

				arslogon("authorization", u_in, p_in);
				if (SuccessAuth) return;
				exitLogon = 1;
			}
			else if (key == 27) {
				writeLog("SHUTDOWN_FROM_LOGON", "INFO");
				arsinit("shutdown");
				return;
			}
		}
	}
}

void arslogon(string_view authority, const string& username, string_view password) {
	if (authority == "init") {
		if (arslogonInitializated) return;
		arslogonInitializated = 1;
		hOriginalBuffer = GetStdHandle(STD_OUTPUT_HANDLE);

		hSasBuffer = CreateConsoleScreenBuffer(
			GENERIC_READ | GENERIC_WRITE,
			FILE_SHARE_READ | FILE_SHARE_WRITE,
			NULL,
			CONSOLE_TEXTMODE_BUFFER,
			NULL
		);

		if (hSasBuffer == INVALID_HANDLE_VALUE) {
			hSasBuffer = NULL;
			writeLog("arslogon: Failed to create SAS buffer", "CRITICAL");
		}
		return;
	}
	else if (authority == "authorization" || authority == "specialauthorization") {
		string p_in(password);
		loginAttempts = 0;
		if (fileExists(failFile)) {
			ifstream f(failFile);
			f >> loginAttempts;
		}
		check_AUTHORITY();
		check_kernel();
		string kernel_hash_check;
		LSASS("readSAM", &kernel_hash_check, "", "");
		if (kernel_hash_check.find("SYSTEM = " + EXPECTED_SYSTEM_HASH) == string::npos) bsod("2");
		if (requestFromResume) {
			if (currentUser == "BarOS SERVICE\\TrustedInstaller" ||
				currentUser == "BarOS SERVICE\\SysPulse" ||
				currentUser == "BarOS SERVICE\\NetMonitor") interfaceScreen();
			string command = p_in;
			command = trim(command);
			for (char& c : command) {
				c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
			}

			if (command == "reboot") {
				requestFromResume = 0;
				writeLog("REBOOT_FROM_LOGON", "INFO");
				arsinit("reboot");
				return;
			}
			else if (command == "shutdown") {
				requestFromResume = 0;
				writeLog("SHUTDOWN_FROM_LOGON", "INFO");
				arsinit("shutdown");
				return;
			}
		}
		DWORD resCheck = LSASS("CheckPass", nullptr, username, p_in);
		if (resCheck == USER_NOT_FOUND) {
			if (!requestFromResume) {
				PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
				cout << "[ ERROR ] User not found." << endl;
				pause();
				return;
			}
			else {
				bsod("18");
			}
		}
		if (authority == "specialauthorization" && IsSystem() && GetSID() != "S-7-0-8") {
			resCheck = SUCCESS_CHECK_PASSWORD;
		}

		if (resCheck == SUCCESS_CHECK_PASSWORD) {
			// Success
			SuccessAuth = 0;
			auto trigerrtok = [&]() {
				cout << "Critical error while creating a token! Login isn't possible." << endl;
				writeLog("arslogon: The token wasn't created; further login isn't possible.", "AUDIT");
				pause();
				return;
				};
			if (authority == "specialauthorization" && IsSystem() && GetSID() != "S-7-0-8") {
				if (LSASS("CreateTokenNoPass", nullptr, username, p_in) == ERROR_ACCESS_DENIED_TOKEN) trigerrtok();
			}
			else {
				if (LSASS("CreateToken", nullptr, username, p_in) == ERROR_ACCESS_DENIED_TOKEN) trigerrtok();
			}
			if (!requestFromResume) {
				fs::remove(failFile);

				currentUser = username;
			}
			if (currentUser == "SYSTEM") {
				if (!requestFromResume) {
					CurrentPath = sysProf;
				}
				currentUser = "BarOS AUTHORITY\\SYSTEM";
				regKey = "SYSTEM_COLOR";
			}
			else if (currentUser == "SYSTEM ADMINISTRATOR") {
				if (!requestFromResume) {
					CurrentPath = usersRoot + "\\SYSTEM ADMINISTRATOR";
				}
				regKey = "ADMIN_COLOR";
			}
			else {
				if (!requestFromResume) {
					CurrentPath = usersRoot + "\\" + currentUser;
				}
				regKey = "USER_COLOR";
			}

			fs::create_directories(CurrentPath);
			SetCurrentDirectoryA(CurrentPath.c_str());

			if (currentUser == "Armsoup") {
				cout << "[ ERROR ] Login denied by the system" << endl;
				pause();
				return;
			}
			if (lockdown && GetSID() != "S-7-0-9") {
				cout << "[ ERROR ] Login denied by registry policy" << endl;
				pause();
				return;
			}
			if (currentUser.find("BarOS SERVICE") == 0) {
				cout << "[ ERROR ] Login for service accounts is prohibited." << endl;
				writeLog("A clumsy attempt to log in posing as the service.", "INFO");
				pause();
				return;
			}
			// Welcome animation
			SuccessAuth = 1;
			if (!requestFromResume) {
				userHome = CurrentPath;
			}
			else {
				if (currentUser != "BarOS AUTHORITY\\SYSTEM") {
					userHome = usersRoot + "\\" + currentUser;
				}
				else {
					userHome = sysProf;
				}
			}
			string color_welcome_screen;
			PlaySound(MAKEINTRESOURCE(IDR_WAVE2), GetModuleHandle(NULL), SND_RESOURCE | SND_ASYNC);
			if (regKey == "SYSTEM_COLOR") color_welcome_screen = systemColor;
			if (regKey == "ADMIN_COLOR") color_welcome_screen = adminColor;
			if (regKey == "USER_COLOR") color_welcome_screen = userColor;
			setColor(color_welcome_screen);
			clearScreen();

			const string welcomeFrames[] = {
			 "Applying your personal settings   ",
			 "Applying your personal settings.  ",
			 "Applying your personal settings.. ",
			 "Applying your personal settings..."
			};
			const int welcomeFrameCount = 4;

			for (int i = 0; i < 9; i++) {
				string frame;
				HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
				SetConsoleCursorPosition(hConsole, COORD{ 0, 0 });
				frame += "======================================================================================================================  \n";
				frame += "                                                            ARSLOGON  \n";
				frame += "======================================================================================================================  \n";
				frame += "                                                          " + getOSName() + "  \n\n";
				frame += "         Build: " + currentBuild + "  \n";
				frame += "         Kernel: BarOS " + VersionBarOSkrnl + "  \n";
				frame += "         Uptime: " + getUptime() + "                                                                               \n\n";
				frame += "                                                " + welcomeFrames[i % welcomeFrameCount] + "  \n";

				cout << frame << flush;
				Sleep(500);
			}
			defaultuserHome = userHome;
			if (regKey == "SYSTEM_COLOR") color_user = systemColor;
			if (regKey == "ADMIN_COLOR") color_user = adminColor;
			if (regKey == "USER_COLOR") color_user = userColor;
			fs::create_directories(userHome + "\\USER_DATA");
			ConfigPath = userHome + "\\USER_DATA" + "\\BAROS_USER_DATA.sys";
			if (fileExists(ConfigPath)) {
				ifstream config(ConfigPath);
				string line;
				while (getline(config, line)) {
					size_t sep = line.find('=');
					if (sep == string::npos) continue;
					string key = line.substr(0, sep);
					string value = line.substr(sep + 1);

					if (value.empty()) continue;

					try {
						if (key == "LOGOUT_TIMEOUT") logoutTimeout = stoi(value);
						else if (key == "USER_DEFAULT_HOME") defaultuserHome = value;
						else if (key == "COLOR") color_user = value;
						else if (key == "ENABLE_AUTORUN") autorun = stoi(value);
					}
					catch (...) {
						continue;
					}
				}
				if (!requestFromResume) {
					CurrentPath = defaultuserHome;
				}
				fs::create_directories(CurrentPath);
				SetCurrentDirectoryA(CurrentPath.c_str());
			}
			if (requestFromResume) {
				fs::remove(configRoot + "\\hibernate.sys");
			}
			requestFromResume = 0;
			return;
		}
		else {
			if (!requestFromResume) {
				loginAttempts++;
				ofstream f(failFile);
				f << loginAttempts;
				f.close();
				SuccessAuth = 0;

				PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
				cout << "[ ERROR ] Password incorrect. (Attempt " << loginAttempts << "/" << MAX_LOGIN_ATTEMPTS << ")" << endl;
				if (loginAttempts >= MAX_LOGIN_ATTEMPTS) {
					bsod("9");
					return;
				}
				pause();
				return;
			}
			else {
				PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
				cout << "[ ERROR ] Password incorrect." << endl;
				pause();
				return;
			}
		}
	}
	if (authority == "SudoAuth") {
		string a_p;
		sudo_command = 0;
		char ch;
		while ((ch = _getch()) != '\r') {
			if (ch == '\b') {
				if (!a_p.empty()) {
					a_p.pop_back();
					cout << "\b \b";
				}
			}
			else {
				a_p += ch;
				cout << '*';
			}
		}
		cout << endl;

		if (LSASS("CheckPassNoLog", nullptr, adminUser, a_p) == SUCCESS_CHECK_PASSWORD || LSASS("CheckPassNoLog", nullptr, "SYSTEM ADMINISTRATOR", a_p) == SUCCESS_CHECK_PASSWORD) {
			writeLog("SUDO_EXEC: " + t_c + " BY " + currentUser, "WARNING");
			ex_c = t_c;
			sudo_command = 1;
			if (!IsGuest() && !IsService()) {
				if (LSASS("CreateToken", nullptr, adminUser, a_p) == ERROR_ACCESS_DENIED_TOKEN) {
					LSASS("CreateToken", nullptr, "SYSTEM ADMINISTRATOR", a_p);
				}
			}
			core(ex_c);
		}
		else {
			sudo_command = 0;
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Access denied." << endl;
		}
		return;
	}
	else if (authority == "SystemShutdown") {
		if (hSasBuffer && hSasBuffer != INVALID_HANDLE_VALUE) {
			CloseHandle(hSasBuffer);
		}
		if (hSession0Buffer && hSession0Buffer != INVALID_HANDLE_VALUE) {
			CloseHandle(hSession0Buffer);
		}
		hSasBuffer = NULL;
		hOriginalBuffer = NULL;
		hSession0Buffer = NULL;
		arslogonInitializated = 0;
		sam_cache.clear();
		sam_loaded = 0;
		driverCommands.clear();
		g_antiHackAlive = 0;
		g_samViolation = 0;
		sudo_command = 0;
		SuccessAuth = 0;
		requestFromResume = 0;
		loginAttempts = 0;
		failFile.clear();
		t_c.clear();
		ex_c.clear();
		currentUser.clear();
		adminUser.clear();
		CurrentPath.clear();
		userHome.clear();
		Token.sid.clear();
		Token.privilege = PRIV_NONE;
		ConfigPath.clear();
		defaultuserHome.clear();
		color_user.clear();
		regKey = "SYSTEM_COLOR";
		return;
	}
	if (authority == "SecureAS_lockmenu") {
		if (!hSasBuffer || !SetConsoleActiveScreenBuffer(hSasBuffer)) {
			// Very clever words, in the spirit of Microsoft
			cout << "Critical error in the arslogon subsystem; this call isn't available." << endl;
			return;
		}
		CONSOLE_SCREEN_BUFFER_INFO csbi;
		GetConsoleScreenBufferInfo(hSasBuffer, &csbi);
		DWORD written;
		COORD home = { 0, 0 };
		DWORD cells = csbi.dwSize.X * csbi.dwSize.Y;
		FillConsoleOutputCharacterA(hSasBuffer, ' ', cells, home, &written);
		FillConsoleOutputAttribute(hSasBuffer, 0x0F, cells, home, &written);
		SetConsoleCursorPosition(hSasBuffer, home);
		SetConsoleTextAttribute(hSasBuffer, 0x0F);
		string menu = "Secure Settings\n"
			"                                                 1. Logout\n"
			"                                                 2. Passwd\n"
			"                                                 3. Shutdown\n"
			"                                                 4. Reboot\n"
			"                                                 5. Help\n"
			"                                                 6. Return\n"
			"\n\n"
			"Automatically logout after " + to_string(logoutTimeout) + " seconds...\n"
			"Select option (1-6): ";
		DWORD len = (DWORD)menu.length();
		WriteConsoleA(hSasBuffer, menu.c_str(), len, &written, NULL);
		DWORD64 startTime = GetTickCount64();
		char ch = '1'; // default

		while (GetTickCount64() - startTime < (DWORD64)(logoutTimeout * 1000)) {
			if (_kbhit()) {
				ch = _getch();
				break;
			}
			Sleep(100);
		}
		SetConsoleActiveScreenBuffer(hOriginalBuffer);
		cout << endl;
		switch (ch) {
		case '1': core("lock"); return;
		case '2': core("passwd"); return;
		case '3': core("shutdown"); return;
		case '4': core("reboot"); return;
		case '5': core("help"); return;
		case '6': return;
		}
	}
	if (authority == "waitMode") {
		clearScreen();
		setColor("0f");
		cout << "\n\n                                                  " << getOSName() << "\n\n";
		pause();
		string p_in;
		while (true) {
			if (LSASS("CheckPassNoLog", nullptr, currentUser, "") == SUCCESS_CHECK_PASSWORD || GetSID() == "S-7-0-1") break;
			cout << "Enter password for " << currentUser << ": ";
			// Hide password input
			char ch;
			while ((ch = _getch()) != '\r') {
				if (ch == '\b') {
					if (!p_in.empty()) {
						p_in.pop_back();
						cout << "\b \b";
					}
				}
				else {
					p_in += ch;
					cout << '*';
				}
			}
			cout << endl;
			DWORD result = LSASS("CheckPass", nullptr, currentUser, p_in);
			if (result == USER_NOT_FOUND) {
				PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
				cout << "[ ERROR ] Has your user... disappeared?" << endl;
				pause();
				core("lock");
			}

			if (result == SUCCESS_CHECK_PASSWORD) break;
			else {
				clearScreen();
				PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
				cout << "[ ERROR ] Password incorrect." << endl;
				pause();
				continue;
			}
		}
		applyColor();
		return;
	}
	if (authority == "logoutRequest") {
		clearScreen();
		PlaySound(MAKEINTRESOURCE(IDR_WAVE3), GetModuleHandle(NULL), SND_RESOURCE | SND_ASYNC);
		setColor("1f");
		cout << "                                                  " << getOSName() << endl;
		cout << "\n\n                                             Saving your settings...\n\n";
		ConfigPath = userHome + "\\USER_DATA" + "\\BAROS_USER_DATA.sys";
		fs::create_directories(userHome + "\\USER_DATA");
		stringstream ss;
		ss << "LOGOUT_TIMEOUT=" << logoutTimeout << endl;
		ss << "USER_DEFAULT_HOME=" << defaultuserHome << endl;
		ss << "COLOR=" << color_user << endl;
		ss << "ENABLE_AUTORUN=" << autorun << endl;
		writeFile(ConfigPath, ss.str());
		if (IsGuest()) {
			userHome = sysProf;
			CurrentPath = sysProf;
			SetCurrentDirectoryA(sysProf.c_str());
			fs::path pathToRemove = usersRoot + "\\GUEST";
			if (fs::exists(pathToRemove)) {
				fs::remove_all(pathToRemove);
			}
		}
		fake_ram.clear();
		Token.sid.clear();
		Token.privilege = PRIV_SYSTEM;
		Sleep(2000);
		return;
	}
	if (authority == "emergency_reboot") {
		clearScreen();
		setColor("5b");
		cout << endl;
		cout << endl;
		cout << "                                                 Please Wait..." << endl;
		Sleep(500);
		cout << "                                             terminating ArsLogon..." << endl;
		Sleep(1000);
		bsod("DIED");
	}
	clearScreen();
	setColor("5b");
	cout << endl;
	cout << endl;
	cout << "                                                 Please Wait..." << endl;
	Sleep(600000);
	bsod("DIED");
}

void applyColor() {
	string color;
	if (regKey == "SYSTEM_COLOR") color = systemColor;
	if (regKey == "ADMIN_COLOR") color = adminColor;
	if (regKey == "USER_COLOR") color = userColor;
	setColor(color);
	if (fileExists(ConfigPath)) {
		setColor(color_user);
	}
}

// =====================================================================
// INTERFACE AND COMMAND LOOP
// =====================================================================

void interfaceScreen() {
	clearScreen();
	if (GetSID() != "S-7-0-1") { successfulboot = bootcount; saveBCD(); }
	if (GetSID() == "S-7-0-8") {
		cout << "CRITICAL ERROR: Access for restricted service accounts is prohibited." << endl;
		pause();
		logonScreen();
	}

	if (GetSID() == "S-7-0-18") {
		currentUser = "BarOS SERVICE\\TrustedInstaller";
		userHome = sysServices + "\\TrustedInstaller";
		CurrentPath = userHome;
		fs::create_directories(CurrentPath);
	}
	if (GetSID() == "S-7-0-19") {
		currentUser = "BarOS SERVICE\\SysPulse";
		userHome = sysServices + "\\SysPulse";
		CurrentPath = userHome;
		fs::create_directories(CurrentPath);
	}
	if (GetSID() == "S-7-0-20") {
		currentUser = "BarOS SERVICE\\NetMonitor";
		userHome = sysServices + "\\NetMonitor";
		CurrentPath = userHome;
		fs::create_directories(CurrentPath);
	}
	if (GetSID() == "S-7-0-1") {
		currentUser = "BarOS\\KERNEL";
		userHome = sysProf;
		CurrentPath = userHome;
		fs::create_directories(CurrentPath);
	}
	if (NotDefined() && !EnableAnonymousLogin) {
		arsinit("reboot");
	}

	SetCurrentDirectoryA(CurrentPath.c_str());

	clearScreen();
	if (diagnostic != 0 || rec || earlycons) setColor("0e");
	if (safeMode) setColor("07");

	cout << getOSName() << " [Build " << currentBuild << "] - Session: " << currentUser;
	cout << " (SAFE MODE: " << safeMode << ")" << endl;
	cout << "Profile: " << CurrentPath << endl;
	cout << "Have ideas or found a bug? Visit: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus/discussions" << endl;
	cout << "Or: https://t.me/+8FQ20tOaKI5lNGMy" << endl;
	cout << "----------------------------------------------------------------------------------------------------------------------" << endl;

	// Check autorun
	if (!safeMode && !rec && diagnostic == 0 && !earlycons) {
		string alertFile = userHome + "\\alert.sys";
		if (fileExists(alertFile)) {
			setColor("4f");
			cout << "======================================================================================================================" << endl;
			cout << "                                                    CRITICAL SYSTEM ALERT" << endl;
			cout << "======================================================================================================================" << endl;
			cout << endl;
			cout << "                                                   " << readFile(alertFile) << endl;
			cout << endl;
			cout << "----------------------------------------------------------------------------------------------------------------------" << endl;
			cout << endl;
			pause();
			fs::remove(alertFile);
			writeLog("ALERT_VIEVED: " + currentUser, "INFO");
			applyColor();
		}
		if (fileExists(configRoot + "\\update.available")) {
			string tag = readFile(configRoot + "\\update.available");
			if (currentBuild == tag) {
				fs::remove(configRoot + "\\update.available");
				applyColor();
			}
			setColor("4f");
			cout << "======================================================================================================================" << endl;
			cout << "                                                    ARSLANIUS UPDATE" << endl;
			cout << "======================================================================================================================" << endl;
			cout << "  A new version is available: " << tag << endl;
			cout << "  Current build: " << currentBuild << endl;
			cout << "  Type 'update-install' to install" << endl;
			cout << "======================================================================================================================" << endl;
			pause();
			applyColor();
		}
		string mailFile = userHome + "\\mail.txt";
		if (fileExists(mailFile)) {
			cout << "[ MAIL ] You have unread messages! Type \"mail-read\"." << endl;
		}
		if (autorun) {
			string autorunFile = userHome + "\\autorun.txt";
			if (fileExists(autorunFile)) {
				string cmdLine = trim(readFile(autorunFile));
				if (!cmdLine.empty()) {
					cout << "[ AUTO ] Starting: " << cmdLine << "..." << endl;
					core(cmdLine);
				}
			}
		}
	}

	cmdLoop();
}

void cmdLoop() {
	while (true) {
		try {
			// Prompt
			if (sudo_command) {
				LSASS("CreateTokenNoPass", nullptr, currentUser, "");
				sudo_command = 0;
			}
			cmdcalls = 0;
			cout << currentUser << "@ARSLANIUS> ";
			string cmd;

			while (true) {
				if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) &&
					(GetAsyncKeyState(VK_MENU) & 0x8000) &&
					(GetAsyncKeyState(VK_SHIFT) & 0x8000)) {

					while (GetAsyncKeyState(VK_SHIFT) & 0x8000) {
						Sleep(50);
					}
					if (!IsService() && GetSID() != "S-7-0-1") {
						arslogon("SecureAS_lockmenu", "", "");
						break;
					}
				}

				if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) &&
					(GetAsyncKeyState(VK_MENU) & 0x8000) &&
					(GetAsyncKeyState('K') & 0x8000)) {

					while (GetAsyncKeyState('K') & 0x8000) {
						Sleep(50);
					}
					if (!IsService() && GetSID() != "S-7-0-1") {
						BarOSkrnl("reload");
						break;
					}
				}

				if (g_samViolation) {
					g_samViolation = 0;
					acpiRequest = 19;
					throw SessionEnd{ 2 };
				}

				if (_kbhit()) {
					char ch = _getch();

					if (ch == '\r' || ch == '\n') {
						cout << endl;
						break;
					}
					else if (ch == '\b') {
						if (!cmd.empty()) {
							cmd.pop_back();
							cout << "\b \b";
						}
					}
					else if (ch >= 32 && ch <= 126) {
						cmd += ch;
						cout << ch;
					}
				}

				Sleep(10);
			}

			cmd = trim(cmd);
			if (cmd.empty()) continue;

			core(cmd);
		}
		catch (const SessionEnd&) { throw SessionEnd{ acpiRequest }; }
		catch (const exception& e) {
			cout << endl;
			cout << "The command failed with an error: " << e.what() << endl;
			continue;
		}
		catch (...) {
			cout << endl;
			cout << "The command finished with an unexpected error" << endl;
			continue;
		}
	}
}

void core(const string& cmd) {
	vector<string> parts = split(cmd, ' ');
	if (parts.empty()) return;

	if (NotDefined() || GetSID() == "S-7-0-8") {
		currentUser = "BarOS INDETERMINATE\\ANONYMOUS";
		bool allowed = false;
		vector<string> aCmds = { "cls", "reboot", "shutdown", "auth" };
		for (const string& c : aCmds) {
			if (trim(cmd) == c) { allowed = true; break; }
		}
		if (!allowed) {
			cout << "[ SECURITY ] You don't have permission to execute any commands other than reboot, shutdown, auth, and cls." << endl;
			return;
		}
	}

	if (cmd == "arsinit") {
		arsinit("");
	}
	if (cmd == "arslogon -emergency reboot" || cmd == "rebootemer") {
		arslogon("emergency_reboot", "", "");
	}
	if (cmd == "arslogon") {
		if (!IsService()) {
			arslogon("", "", "");
		}
	}
	if (cmd == "lockmenu") {
		if (!IsService() && GetSID() != "S-7-0-1") {
			arslogon("SecureAS_lockmenu", "", "");
		}
	}
	if (cmd == "hotreload") {
		if (!IsService() && GetSID() != "S-7-0-1") {
			BarOSkrnl("reload");
		}
	}
	cmdcalls++;
	string firstWord = parts[0];
	string rest;
	if (parts.size() > 1) {
		rest = parts[1];
		for (size_t i = 2; i < parts.size(); i++) {
			rest += " " + parts[i];
		}
	}

	ex_c = cmd;
	string f_w = firstWord;
	t_c = rest;
	if (cmdcalls >= 6) {
		clearScreen();
		cout << "Stopping recursion..." << endl;
		cmdLoop();
		return;
	}

	string aliases;
	if (!safeMode) {
		string aliasFile = userHome + "\\USER_DATA\\aliases.cfg";
		if (fileExists(aliasFile)) {
			aliases = readFile(aliasFile);
			istringstream iss(aliases);
			string line;
			while (getline(iss, line)) {
				size_t eq = line.find('=');
				if (eq == string::npos) continue;
				string name = trim(line.substr(0, eq));
				string target = trim(line.substr(eq + 1));
				if (name == f_w) {
					string newCmd = target;
					if (!t_c.empty()) newCmd += " " + t_c;
					core(newCmd);
					return;
				}
			}
		}
	}
	// Handle sudo
	if (f_w == "sudo" || f_w == "Sudo") {
		if (t_c.empty()) {
			cout << "Usage: sudo [command]" << endl;
			return;
		}
		if (IsService() || IsSystem() || IsAdmin()) {
			ex_c = t_c;
			core(ex_c);
			return;
		}
		if (!adminUser.empty()) cout << "Enter ADMIN (or for " << adminUser << ") password: ";
		else cout << "Enter ADMIN password: ";
		arslogon("SudoAuth", "", "");
		return;
	}

	// Command routing
	transform(ex_c.begin(), ex_c.end(), ex_c.begin(), ::tolower);

	if (IsGuest()) {
		bool allowed = false;
		vector<string> guestCmds = { "help", "game.bsodrunner", "nano", "alias", "lock", "license", "confeditor", "hibernate", "wait_mode", "echo",
									 "lockmenu", "cls", "ver", "whoami", "old.calculator", "cat", "rm", "mkdir", "touch", "cd", "ls",
									 "calc", "notepad", "reboot", "shutdown" };
		for (const string& c : guestCmds) {
			if (ex_c == c) { allowed = true; break; }
		}
		if (!allowed) {
			cout << "[ SECURITY ] Guest can't use this command." << endl;
			return;
		}
	}

	if (GetSID() == "S-7-0-1" && IsSystem()) {
		bool restricted = false;
		vector<string> kernelCmds = { "lock", "lockmenu", "auth", "anonymous" };
		for (const string& c : kernelCmds) {
			if (ex_c == c) { restricted = true; break; }
		}
		if (restricted) {
			cout << "[ SECURITY ] You can't log out of your account." << endl;
			return;
		}
	}

	if (GetSID() == "S-7-0-18" && IsService() && IsSystem()) {
		bool allowed = false;
		vector<string> tiCmds = { "help", "mv", "wu", "nano", "update-check", "update-install", "old.calculator",
								  "text_to_sha256", "bcdboot", "license", "hibernate", "calc", "cp", "rm", "touch", "edit",
								  "echo", "bcdedit", "mkdir", "ls", "cd", "cat", "ren",
								  "reset", "reboot_to_recovery", "cls", "ver", "whoami",
								  "events", "sfc", "adduser", "deluser", "regedit",
								  "reboot", "shutdown" };
		for (const string& c : tiCmds) {
			if (ex_c == c) { allowed = true; break; }
		}
		if (!allowed) {
			cout << "[ SECURITY ] Restricted." << endl;
			return;
		}
	}

	if (GetSID() == "S-7-0-19" && IsService()) {
		bool allowed = false;
		vector<string> spCmds = { "help", "ls", "sysinfo", "license", "hibernate", "events", "report", "echo",
								  "taskmgr", "cd", "cat", "reboot", "shutdown",
								  "reboot_to_recovery", "cls", "ver", "whoami" };
		for (const string& c : spCmds) {
			if (ex_c == c) { allowed = true; break; }
		}
		if (!allowed) {
			cout << "[ SECURITY ] Restricted." << endl;
			return;
		}
	}

	if (GetSID() == "S-7-0-20" && IsService()) {
		bool allowed = false;
		vector<string> nmCmds = { "help", "reboot", "ping", "license", "hibernate", "netstat", "ipconfig",
								  "echo", "tracert", "nslookup", "arp", "route",
								  "shutdown", "cls", "whoami" };
		for (const string& c : nmCmds) {
			if (ex_c == c) { allowed = true; break; }
		}
		if (!allowed) {
			cout << "[ SECURITY ] Restricted." << endl;
			return;
		}
	}

	if (safeMode && !IsSystem()) {
		bool allowed = false;
		vector<string> safeCmds = { "help", "lock", "nano", "wu", "update-check", "wait_mode", "alias",
									"echo", "bcdboot", "bcdedit", "rm", "touch", "mkdir", "license", "hibernate",
									"ls", "cd", "cat", "ren", "backup", "backup-restore", "lockmenu", "mv", "cp",
									"sysinfo", "reset", "reboot_to_recovery", "report",
									"cls", "ver", "calc", "whoami", "events", "sfc", "restore-point",
									"restore", "adduser", "deluser", "regedit", "reboot",
									"shutdown" };
		for (const string& c : safeCmds) {
			if (ex_c == c) { allowed = true; break; }
		}
		if (!allowed) {
			cout << "[ SECURITY ] Safe mode restriction." << endl;
			return;
		}
	}

	if (IsAdmin()) {
		bool restricted = false;
		vector<string> adminCmds = { "arsstore", "game.bsodrunner", "notepad" };
		for (const string& c : adminCmds) {
			if (ex_c == c) { restricted = true; break; }
		}
		if (restricted) {
			cout << "[ SECURITY ] ArsStore, game.bsodrunner, and notepad don't launch with administrator privileges." << endl;
			return;
		}
	}

	if (IsUser()) {
		bool restricted = false;
		vector<string> userCmds = { "sc", "msg-all", "as-var", "broadcast", "alert", "text_to_sha256", "guest-toggle",
									"adduser", "deluser", "sfc", "events", "switchtosession0", "edit", "bcdboot", "bcdedit",
									"regedit", "ipconfig", "arp", "route", "netstat", "nslookup", "tracert",
									"bsod", "reset", "rm", "report", "reboot_to_recovery" };
		for (const string& c : userCmds) {
			if (ex_c == c) { restricted = true; sudo_command = 0; break; }
		}
		if (restricted) {
			cout << "Error: Access Denied. Use \"sudo " << ex_c << "\"." << endl;
			sudo_command = 0;
			return;
		}
	}

	if (ex_c == "help" || ex_c == "?") {
		cout << "Built-in commands:" << endl;
		cout << " Apps: Notepad, old.calculator, Calc, taskmgr, confeditor, license, edit, install, regedit, ArsStore, sysinfo, game.bsodrunner\n" << endl;
		cout << " System: Help, Lock, wu, update-install, lockmenu, hotreload, nano, anonymous, auth, hibernate, sudo, cls, Shutdown, ver, whoami, alias, reboot, clean, events, restore-point, restore, echo, passwd, backup, backup-restore, ls, wait_mode, cd, cat, ren, mkdir, touch, cp, rebootemer or arslogon -emergency reboot, mv, autorun, as-interpreter\n" << endl;
		cout << " Admin: adduser, deluser, alert, sc, Guest, switchtosession0, godmode, text_to_sha256, report, reset, reboot_to_recovery, as-var, bsod, rm, netstat, ipconfig, tracert, nslookup, arp, route, bcdboot, bcdedit\n" << endl;
		if (!driverCommands.empty()) {
			cout << "Driver commands:\n ";
			bool first = 1;
			for (const auto& pair : driverCommands) {
				if (!first) {
					cout << ", ";
				}
				cout << pair.first;
				first = 0;
			}
			cout << endl;
		}
		if (!trim(aliases).empty()) {
			cout << "Your aliases:\n ";
			istringstream iss(aliases);
			string line;
			bool first = 1;

			while (getline(iss, line)) {
				line = trim(line);
				if (line.empty()) continue;

				size_t pos = line.find('=');
				if (pos != string::npos) {
					string key = trim(line.substr(0, pos));
					if (!key.empty()) {
						if (!first) {
							cout << ", ";
						}
						cout << key;
						first = 0;
					}
				}
			}
			cout << endl;
		}
	}
	else if (ex_c == "cls") interfaceScreen();
	else if (ex_c == "ver") cout << getOSName() << " [Build " << currentBuild << "]" << endl;
	else if (ex_c == "as-var") {
		while (true) {
			clearScreen();
			cout << "Select an action:" << endl;
			cout << "1. Add variable" << endl;
			cout << "2. Del variable" << endl;
			cout << "3. Exit" << endl;
			cout << "Your action: ";
			char choice = _getch();
			cout << choice << endl;
			if (choice == '3') break;
			switch (choice) {
			case '1': {
				lock_guard<mutex> lock(ram_mutex);
				cout << "Already existing variables:" << endl;
				for (const auto& [address, cell] : fake_ram) {
					cout << address << " = " << cell.value << endl;
				}
				cout << "Enter the name of the new variable: ";
				string namevar;
				string valuevar;
				getline(cin, namevar);
				if (!namevar.empty()) {
					if (fake_ram.find(namevar) == fake_ram.end()) {
						cout << "Enter the value of the new variable: ";
						getline(cin, valuevar);
						if (!valuevar.empty()) {
							fake_ram[namevar] = { valuevar, chrono::steady_clock::now() };
							if (fake_ram.find(namevar) != fake_ram.end()) {
								cout << "The Arslan Script variable has been successfully created!" << endl;
								pause();
							}
						}
					}
					else {
						cout << "Variable " << namevar << " already exists" << endl;
						pause();
					}
				}
				break;
			}
			case '2': {
				lock_guard<mutex> lock(ram_mutex);
				cout << "Already existing variables:" << endl;
				for (const auto& [address, cell] : fake_ram) {
					cout << address << " = " << cell.value << endl;
				}
				cout << "Enter the name of the variable you want to delete: ";
				string namevar;
				getline(cin, namevar);
				if (!namevar.empty()) {
					if (fake_ram.find(namevar) != fake_ram.end()) {
						fake_ram.erase(namevar);
						if (fake_ram.find(namevar) == fake_ram.end()) {
							cout << "The Arslan Script variable has been successfully deleted!" << endl;
							pause();
						}
					}
					else {
						cout << "The variable " << namevar << " doesn't exist" << endl;
						pause();
					}
				}
				break;
			}
			}
		}
	}
	else if (ex_c == "whoami") {
		cout << "Current User: " << currentUser << endl;
		cout << "SID: " << GetSID() << endl;
		cout << "Privilege: ";
		if (IsGuest()) cout << "Guest" << endl;
		else if (IsUser()) cout << "User" << endl;
		else if (IsAdmin()) cout << "Admin" << endl;
		else if (IsService()) cout << "Service" << endl;
		else if (IsSystem()) cout << "SYSTEM" << endl;
		else cout << "Unknown Error" << endl;
		cout << "Path: " << CurrentPath << endl;
	}
	else if (ex_c == "sc") {
		while (true) {
			string name;
			clearScreen();
			cout << "======================================================================================================================" << endl;
			cout << "                                                    ARSLANIUS SERVICE CONTROL" << endl;
			cout << "======================================================================================================================" << endl;
			cout << " [1] SysPulse" << endl;
			cout << " [2] NetMonitor" << endl;
			cout << " [3] TrustedInstaller" << endl;
			cout << " [4] ARSUpdate" << endl;
			cout << " [5] MemoryGuard" << endl;
			cout << " [6] LSASSSecurityChecker" << endl;
			cout << " [0] Exit" << endl;
			cout << "----------------------------------------------------------------------------------------------------------------------" << endl;
			cout << "Select number: ";
			char choice = _getch();
			cout << choice << endl;
			if (choice == '0') break;
			switch (choice) {
			case '1': ServActive = &isSysPulseActive;   name = "SysPulse"; break;
			case '2': ServActive = &isNetMonitorActive; name = "NetMonitor"; break;
			case '3': ServActive = &isTrustedInsActive; name = "TrustedInstaller"; break;
			case '4': ServActive = &isARSUpdateActive;  name = "ARSUpdate"; break;
			case '5': ServActive = &isMemGuardActive;   name = "MemoryGuard"; break;
			case '6': ServActive = &isLSCActive;        name = "LSASSSecurityChecker"; break;
			}
			while (!name.empty() && ServActive != nullptr) {
				clearScreen();
				cout << "======================================================================================================================" << endl;
				cout << "                                                        " << name << endl;
				cout << "======================================================================================================================" << endl;
				cout << "Status: " << (*ServActive ? "RUNNING" : "STOPPED") << endl;
				if (name != "MemoryGuard" && name != "LSASSSecurityChecker") {
					cout << " [1] Start/Stop" << endl;
					cout << " [2] Restart" << endl;
				}
				cout << " [0] Back" << endl;
				cout << "----------------------------------------------------------------------------------------------------------------------" << endl;
				cout << "Select number: ";
				choice = _getch();
				cout << choice << endl;
				if (choice == '0') break;
				if (name != "MemoryGuard" && name != "LSASSSecurityChecker") {
					if (choice == '1') {
						if (!*ServActive) {
							cout << "Starting the " << name << " service..." << endl;
							SERVICES(name);
							Sleep(200);
							if (!*ServActive) cout << "[ WARN ] Service didn't start in time." << endl;
						}
						else {
							cout << "Stopping the " << name << " service..." << endl;
							Terminationservice = name;
							for (int i = 0; i < 100 && *ServActive; i++) Sleep(100);
						}
						pause();
					}
					else if (choice == '2') {
						cout << "Stopping the " << name << " service..." << endl;
						Terminationservice = name;
						for (int i = 0; i < 100 && *ServActive; i++) Sleep(100);
						cout << "Starting the " << name << " service..." << endl;
						SERVICES(name);
						Sleep(200);
						if (!*ServActive) cout << "[ WARN ] Service didn't start in time." << endl;
						pause();
					}
				}
			}
		}
	}
	else if (ex_c == "mail-read") {
		string mailFile = userHome + "\\mail.txt";
		if (fileExists(mailFile)) {
			clearScreen();
			cout << "======================================================================================================================" << endl;
			cout << "                                                        MAILBOX" << endl;
			cout << "======================================================================================================================" << endl;
			cout << endl;
			cout << readFile(mailFile) << endl;
			cout << endl;
			cout << "----------------------------------------------------------------------------------------------------------------------" << endl;
			cout << "Clear mailbox? (Y/N): ";
			char choice = _getch();
			choice = tolower(choice);
			cout << choice << endl;

			switch (choice) {
			case 'y': {
				fs::remove(mailFile);
				cout << "[ OK ] Mailbox cleared." << endl;
				break;
			}
			}
		}
		else {
			cout << "[ INFO ] No mail." << endl;
		}
	}
	else if (ex_c == "license") {
		cout << "======================================================================================================================" << endl;
		cout << "                                                        " << getOSName() << endl;
		cout << "                                                  Copyright (C) 2026 Armsoup" << endl;
		cout << "======================================================================================================================" << endl;
		cout << endl;
		cout << "This program is FREE SOFTWARE under the GNU AGPL - 3.0 license." << endl;
		cout << endl;
		cout << "You MAY:" << endl;
		cout << " -Use it for any purpose" << endl;
		cout << " -Modify it" << endl;
		cout << " -Distribute it" << endl;
		cout << endl;
		cout << "You MUST:" << endl;
		cout << " -Keep the original copyright notice((C) Armsoup)" << endl;
		cout << " -Disclose ALL source code(including your changes)" << endl;
		cout << " -License your modified version under AGPL - 3.0 as well" << endl;
		cout << endl;
		cout << "======================================================================================================================" << endl;
		cout << "!WARNING!" << endl;
		cout << "If you remove the copyright notice, rename the project, or try to hide its origin:" << endl;
		cout << " -Your license is automatically TERMINATED" << endl;
		cout << " -You are violating DMCA(17 U.S.C.§ 1202)" << endl;
		cout << " -The author(I'm, Armsoup) has the right to sue you" << endl;
		cout << " -Maximum statutory damages: up to $150, 000 per work" << endl;
		cout << "In simple terms: STEAL MY CODE, REMOVE MY NAME = YOU'RE F***ED." << endl;
		cout << endl;
		cout << "Full license: https://www.gnu.org/licenses/agpl-3.0.html" << endl;
		cout << "or: https://github.com/Armsoup/ARSLANIUS_C-Plus_Plus?tab=AGPL-3.0-1-ov-file" << endl;
		cout << "Type 'license' on command line to view this again" << endl;
		cout << "======================================================================================================================" << endl;
	}
	else if (ex_c == "mail-send") {
		string m_to, m_text;
		cout << "To user: ";
		getline(cin, m_to);
		m_to = trim(m_to);
		if (m_to.empty()) {
			cout << "[ ERROR ] Username can't be empty." << endl;
			return;
		}
		string hkernel;
		LSASS("readSAM", &hkernel, "", "");
		if (hkernel.find(m_to + " =") == string::npos && hkernel.find(m_to + "=") == string::npos && m_to != "SYSTEM" && m_to != "SYSTEM ADMINISTRATOR") {
			cout << "[ ERROR ] User not found." << endl;
			return;
		}
		cout << "Message: ";
		getline(cin, m_text);
		if (m_text.empty()) {
			cout << "[ ERROR ] Message can't be empty." << endl;
			return;
		}
		string destPath;
		if (m_to == "SYSTEM" || m_to == "BarOS AUTHORITY\\SYSTEM") {
			destPath = sysProf;
		}
		else if (m_to == "SYSTEM ADMINISTRATOR") {
			destPath = usersRoot + "\\SYSTEM ADMINISTRATOR";
		}
		else {
			destPath = usersRoot + "\\" + m_to;
		}
		fs::create_directories(destPath);
		string mailFile = destPath + "\\mail.txt";
		string mailEntry = "[" + getCurrentDateTime() + "] " + "From " + currentUser + ": " + m_text + "\n\n";
		appendFile(mailFile, mailEntry);
		writeLog("MAIL_SENT: " + currentUser, "INFO");
		cout << "[ OK ] Message sent to " << m_to << "." << endl;
	}
	else if (ex_c == "msg-all" || ex_c == "broadcast") {
		string msgText;
		cout << "Global Message: ";
		getline(cin, msgText);
		if (msgText.empty()) {
			cout << "[ ERROR ] Message can't be empty." << endl;
			return;
		}
		string mailEntry = "[" + getCurrentDateTime() + "] " + "[GLOBAL] From " + currentUser + ": " + msgText + "\n\n";
		for (const auto& entry : fs::directory_iterator(usersRoot)) {
			if (entry.is_directory()) {
				string mailFile = entry.path().string() + "\\mail.txt";
				appendFile(mailFile, mailEntry);
			}
		}
		string sysMail = sysProf + "\\mail.txt";
		appendFile(sysMail, mailEntry);
		writeLog("BROADCAST: " + currentUser, "INFO");
		cout << "[ OK ] Broadcast send to all users." << endl;
	}
	else if (ex_c == "alert") {
		string alertText;
		cout << "Alert Message: ";
		getline(cin, alertText);
		if (alertText.empty()) {
			cout << "[ ERROR ] Alert Message can't be empty." << endl;
			return;
		}
		for (const auto& entry : fs::directory_iterator(usersRoot)) {
			if (entry.is_directory()) {
				string alertFile = entry.path().string() + "\\alert.sys";
				writeFile(alertFile, alertText);
			}
		}
		string sysAlert = sysProf + "\\alert.sys";
		writeFile(sysAlert, alertText);
		writeLog("ALERT_SENT: " + alertText, "INFO");
		cout << "[ OK ] Alert deployed to all users." << endl;
	}
	else if (ex_c == "text_to_sha256") {
		string text;
		cout << "Text to convert: ";
		getline(cin, text);
		text = trim(text);
		if (text.empty()) {
			cout << "[ ERROR ] Text can't be empty." << endl;
			return;
		}
		string output = calculateHash(text);
		cout << "SHA256: " << output << endl;
	}
	else if (ex_c == "wu" || ex_c == "update-check") {
		if (!isARSUpdateActive) {
			cout << "CRITICAL ERROR: The update service [ BarOS SERVICE\\ARSUpdate ] isn't running." << endl;
			return;
		}
		cout << "[ BarOS SERVICE\\ARSUpdate ] Checking for updates..." << endl;
		string json = CheckForUpdates();
		if (json.empty()) {
			cout << "[ BarOS SERVICE\\ARSUpdate ] Check failed: no response from GitHub." << endl;
			return;
		}
		string tag = ParseTagName(json);
		if (tag.empty()) {
			cout << "[ BarOS SERVICE\\ARSUpdate ] Check failed: no version in response." << endl;
			return;
		}
		if (IsNewerAvailable(tag, currentBuild)) {
			cout << "[ BarOS SERVICE\\ARSUpdate ] New version available: " << tag << endl;
			cout << "[ BarOS SERVICE\\ARSUpdate ] Current build: " << currentBuild << endl;
			cout << "[ BarOS SERVICE\\ARSUpdate ] Type 'update-install' to download." << endl;
			writeFile(configRoot + "\\update.available", tag);
		}
		else {
			cout << "[ BarOS SERVICE\\ARSUpdate ] Your system is up to date (" << currentBuild << ")." << endl;
		}
	}
	else if (ex_c == "update-install") {
		if (!isARSUpdateActive) {
			cout << "CRITICAL ERROR: The update service [ BarOS SERVICE\\ARSUpdate ] isn't running." << endl;
			return;
		}
		if (!fileExists(configRoot + "\\update.available")) {
			cout << "[ BarOS SERVICE\\ARSUpdate ] No update available. Run 'wu' first." << endl;
			return;
		}
		string tag = trim(readFile(configRoot + "\\update.available"));
		cout << "[ ARSUPDATE ] Preparing to install " << tag << "..." << endl;

		string json = CheckForUpdates();
		if (json.empty()) {
			cout << "[ BarOS SERVICE\\ARSUpdate ] Failed to fetch release info." << endl;
			return;
		}

		string url = ParseDownloadUrl(json, "ARSLANIUS.exe");
		if (url.empty()) {
			cout << "[ BarOS SERVICE\\ARSUpdate ] No ARSLANIUS.exe in release assets." << endl;
			return;
		}

		string destPath = rootPath + "\\ARSLANIUS_" + tag + ".exe";
		cout << "[ ARSUPDATE ] Downloading to " << destPath << "..." << endl;
		if (!DownloadFile(url, destPath)) {
			cout << "[ BarOS SERVICE\\ARSUpdate ] Download failed." << endl;
			writeLog("BarOS SERVICE\\ARSUpdate: download failed: " + url, "WARNING");
			return;
		}

		if ((fs::file_size(destPath) / 1024) < 8192) {
			cout << "[ BarOS SERVICE\\ARSUpdate ] Download failed. The file is less than 8 MB in size." << endl;
			writeLog("BarOS SERVICE\\ARSUpdate: download failed: " + url + ", the file is less than 8 MB", "WARNING");
		}

		writeLog("BarOS SERVICE\\ARSUpdate: downloaded " + tag + " to " + destPath, "INFO");
		cout << "[ OK ] Downloaded: " << destPath << endl;
		cout << "[ BarOS SERVICE\\ARSUpdate ] Size: " << fs::file_size(destPath) / 1024 << " KB" << endl;
		cout << "[ BarOS SERVICE\\ARSUpdate ] To install, close ARSLANIUS, replace the old .exe with the new one, and restart." << endl;
		fs::remove(configRoot + "\\update.available");
	}
	else if (ex_c == "alias") {
		string filename = userHome + "\\USER_DATA\\aliases.cfg";
		if (!fileExists(filename)) writeFile(filename, "");
		string aliases = readFile(filename);
		cout << "Your aliases:" << endl;
		cout << aliases << endl;
		cout << endl;
		cout << "Do you want to remove or add an alias?" << endl;
		cout << "D/A: ";
		char choice = _getch();
		choice = tolower(choice);
		cout << choice << endl;
		if (choice == 'd') {
			string target;
			cout << "Enter alias to remove: ";
			getline(cin, target);
			target = trim(target);
			if (target.empty()) {
				cout << "[ ERROR ] Alias name can't be empty." << endl;
				return;
			}
			istringstream iss(aliases);
			string line, newContent;
			bool found = false;
			while (getline(iss, line)) {
				size_t eq = line.find('=');
				if (eq != string::npos && trim(line.substr(0, eq)) == target) {
					found = true;
					continue;
				}
				newContent += line + "\n";
			}
			if (!found) {
				cout << "[ ERROR ] Alias not found: " << target << endl;
				return;
			}
			writeFile(filename, newContent);
			cout << "[ OK ] Alias removed: " << target << endl;
		}
		else if (choice == 'a') {
			string usercommand;
			cout << "Enter your command: ";
			getline(cin, usercommand);
			usercommand = trim(usercommand);
			if (usercommand.empty()) {
				cout << "[ ERROR ] your command can't be empty." << endl;
				return;
			}
			if (aliases.find(usercommand + "=") != string::npos) {
				cout << "Your command mustn't overlap with existing ones." << endl;
				return;
			}
			string command;
			cout << "Enter the ARSLANIUS command: ";
			getline(cin, command);
			command = trim(command);
			if (command.empty()) {
				cout << "[ ERROR ] Command can't be empty." << endl;
				return;
			}
			appendFile(filename, usercommand + "=" + command + "\n");
			cout << "[ OK ] Alias created: " << usercommand << " -> " << command << endl;
		}
		else {
			cout << "ERROR" << endl;
			return;
		}
	}
	else if (ex_c == "as-interpreter") {
		skip_execution = false;
		string filename;
		cout << "Enter filename: ";
		getline(cin, filename);
		filename = trim(filename);
		filename = rootPath + "\\" + filename;
		try {
			cout << "\n[ SYSTEM ] Initializing as-interpreter..." << endl;
			cout << "--------------------------------------------" << endl;
			runScript(filename);
			cout << "--------------------------------------------" << endl;
			cout << "[ SYSTEM ] Script execution finished." << endl;
			lock_guard<mutex> lock(ram_mutex);
			fake_ram.clear();
		}
		catch (...) {
			lock_guard<mutex> lock(ram_mutex);
			fake_ram.clear();
			cout << "Sorry, but " << filename << " is corrupted." << endl;
		}
		pause();
		return;
	}
	else if (ex_c == "as-pack") {
		string zipName;
		cout << "Enter archive name (ex: backup): ";
		getline(cin, zipName);
		zipName = trim(zipName);
		if (zipName.empty()) {
			cout << "[ ERROR ] Archive name can't be empty." << endl;
			return;
		}
		string zipPath = zipName + ".zip";
		cout << "Select the compression level:" << endl;
		cout << "1. Default" << endl;
		cout << "2. Best" << endl;
		cout << "3. Max (Uber)" << endl;
		cout << "Number: ";
		string choice;
		int level;
		getline(cin, choice);
		cout << choice << endl;
		if (choice == "1") level = MZ_DEFAULT_COMPRESSION;
		else if (choice == "2") level = MZ_BEST_COMPRESSION;
		else if (choice == "3") level = MZ_UBER_COMPRESSION;
		else level = MZ_DEFAULT_COMPRESSION;
		cout << "[ WAIT ] Packing files to " << zipPath << "..." << endl;
		if (fs::exists(zipPath)) fs::remove(zipPath);
		mz_zip_archive zip = {};
		mz_zip_writer_init_file(&zip, zipPath.c_str(), 0);
		fs::path root = fs::current_path();
		for (const auto& entry : fs::recursive_directory_iterator(root)) {
			if (entry.is_regular_file()) {
				string relPath = fs::relative(entry.path(), root).generic_string();
				string filename = entry.path().filename().string();
				if (relPath != zipPath && filename != "ARSLANIUS.exe") {
					cout << "[ PACK ] Adding: " << relPath << endl;
					mz_zip_writer_add_file(&zip, relPath.c_str(), entry.path().string().c_str(), nullptr, 0, level);
				}
			}
			else if (entry.is_directory()) {
				string relPath = fs::relative(entry.path(), root).generic_string() + "/";
				cout << "[ PACK ] Adding folder: " << relPath << endl;
				mz_zip_writer_add_mem(&zip, relPath.c_str(), nullptr, 0, level);
			}
		}

		mz_zip_writer_finalize_archive(&zip);
		mz_zip_writer_end(&zip);
		writeLog("ARCHIVE_CREATED: " + zipPath, "INFO");
		cout << "[ OK ] Archive " << zipPath << " created." << endl;
	}
	else if (ex_c == "as-unpack") {
		string zipName;
		cout << "Enter archive to unpack: ";
		getline(cin, zipName);
		zipName = trim(zipName);
		if (!fileExists(zipName)) {
			cout << "[ ERROR ] Archive not found." << endl;
			return;
		}
		cout << "[ WAIT ] Extracting files..." << endl;
		mz_zip_archive zip = {};
		if (!mz_zip_reader_init_file(&zip, zipName.c_str(), 0)) {
			cout << "[ ERROR ] Failed to open archive." << endl;
			return;
		}
		int numFiles = mz_zip_reader_get_num_files(&zip);
		for (int i = 0; i < numFiles; i++) {
			mz_zip_archive_file_stat fileStat;
			if (mz_zip_reader_file_stat(&zip, i, &fileStat)) {
				fs::path outPath = fileStat.m_filename;
				if (mz_zip_reader_is_file_a_directory(&zip, i)) {
					cout << "[ EXTRACT ] Creating folder: " << outPath.generic_string() << endl;
					fs::create_directories(outPath);
					continue;
				}
				if (outPath.has_parent_path()) {
					fs::create_directories(outPath.parent_path());
				}
				cout << "[ EXTRACT ] Writing: " << outPath.generic_string() << endl;
				size_t uncompSize;
				void* data = mz_zip_reader_extract_to_heap(&zip, i, &uncompSize, 0);
				if (data) {
					string content((char*)data, uncompSize);
					writeFile(outPath.string(), content);
					mz_free(data);
				}
			}
		}
		mz_zip_reader_end(&zip);
		writeLog("ARCHIVE_EXTRACTED: " + zipName, "INFO");
		cout << "[ OK ] Archive extracted." << endl;
	}
	else if (ex_c == "arsstore") {
		while (true) {
			clearScreen();
			cout << "======================================================================================================================" << endl;
			cout << "                                                    ARSLANIUS STORE[v2.0]" << endl;
			cout << "======================================================================================================================" << endl;
			cout << "Available Apps :" << endl;
			cout << " [1] System Scanner(Utility)" << endl;
			cout << " [2] NotePad Lite(Office)" << endl;
			cout << " [3] Calc(Utility)" << endl;
			cout << " [4] Exit Store" << endl;
			cout << "----------------------------------------------------------------------------------------------------------------------" << endl;
			cout << "Select number: ";
			char choice = _getch();
			cout << choice << endl;
			if (choice == '1') installapp("1");
			else if (choice == '2') installapp("2");
			else if (choice == '3') installapp("3");
			else if (choice == '4') break;
		}
	}
	else if (ex_c == "godmode") {
		if (GetSID() != "S-7-0-9") {
			cout << "This command is available only to BarOS AUTHORITY\\SYSTEM." << endl;
			return;
		}
		while (true) {
			cout << endl;
			cout << " 1. All BSoD codes" << endl;
			cout << " 2. Change your SID" << endl;
			cout << " 3. Change your privilege" << endl;
			cout << " 4. Log in as any user without a password" << endl;
			cout << " 5. Exit" << endl;
			cout << "Select an action: ";
			char choice = _getch();
			cout << choice << endl;
			if (choice == '1') {
				cout << "  0. 0x00000001a" << endl;
				for (int i = 1; i <= 19; ++i) {
					cout << "  " << i << ". 0x000000" << (i < 10 ? "0" : "") << i << endl;
				}
				cout << "  666. MANUAL_CRASH" << endl;
				cout << "  DIED. CRITICAL_PROCESS_DIED" << endl;
				cout << "  UNKNOWN. UNKNOWN_ERROR" << endl;
				cout << "Select an action (0-19, DIED or UNKNOWN): ";
				string bsod_code;
				getline(cin, bsod_code);
				if (bsod_code == "0") bsod("1a");
				if (bsod_code == "3") REG_VERSION_FOUND = "666";
				if (bsod_code == "17") load_error("17");
				bsod(bsod_code);
			}
			else if (choice == '2') {
				string newSID;
				cout << " Enter new SID: ";
				getline(cin, newSID);
				newSID = trim(newSID);
				if (newSID.empty()) return;
				Token.sid = newSID;
				return;
			}
			else if (choice == '3') {
				int newPriv = PRIV_SYSTEM;
				cout << "All privileges:" << endl;
				cout << "  0. Exit" << endl;
				cout << "  1. NONE" << endl;
				cout << "  2. NETWORK SERVICE" << endl;
				cout << "  3. LOCAL SERVICE" << endl;
				cout << "  4. GUEST" << endl;
				cout << "  5. USER" << endl;
				cout << "  6. ADMIN" << endl;
				cout << "  7. SYSTEM" << endl;
				cout << " Select a privilege: ";
				char ich = _getch();
				cout << ich << endl;
				if (ich == '0') return;
				if (ich < 1 || ich > 7) {
					cout << "Choose a number from 1 to 7." << endl;
					return;
				}
				newPriv = ich - '1';
				if (newPriv == 0) Token.privilege = PRIV_NONE;
				if (newPriv == 1) Token.privilege = PRIV_NETWORKSERVICE;
				if (newPriv == 2) Token.privilege = PRIV_LOCALSERVICE;
				if (newPriv == 3) Token.privilege = PRIV_GUEST;
				if (newPriv == 4) Token.privilege = PRIV_USER;
				if (newPriv == 5) Token.privilege = PRIV_ADMIN;
				if (newPriv == 6) Token.privilege = PRIV_SYSTEM;
				return;
			}
			else if (choice == '4') {
				clearScreen();
				string u_in;
				cout << "Username: ";
				getline(cin, u_in);
				if (u_in.empty()) return;
				cout << endl;
				clearScreen();
				if (LSASS("CheckPassNoLog", nullptr, u_in, "") != USER_NOT_FOUND) arslogon("logoutRequest", "", "");
				arslogon("specialauthorization", u_in, ":)");
				interfaceScreen();
				return;
			}
			else if (choice == '5') break;
		}
	}
	else if (ex_c == "guest-toggle") {
		cout << "Enable Guest Mode? (Y/N): ";
		char g_act = _getch();
		cout << g_act << endl;
		if (toupper(g_act) == 'Y') {
			string kernel;
			LSASS("readSAM", &kernel, "", "");
			if (kernel.find("GUEST =") != string::npos || kernel.find("GUEST=") != string::npos) {
				cout << "[ ERROR ] GUEST already exists." << endl;
				return;
			}
			string hash = "fac5c96b534af41edd82ce2bb9b89865daff06a5f06b5ddf8760e55c61e56476";
			LSASS("appendSAM", nullptr, "", "GUEST = " + hash + "\n");
			fs::create_directories(usersRoot + "\\GUEST");
			writeLog("GUEST_ENABLED", "INFO");
			cout << "[ OK ] Guest mode ACTIVE. Login: GUEST / No password" << endl;
		}
		else {
			LSASS("delSAM", nullptr, "GUEST", "");
			string guestDir = usersRoot + "\\GUEST";
			if (fs::exists(guestDir)) {
				fs::remove_all(guestDir);
			}
			writeLog("GUEST_DISABLED", "INFO");
			cout << "[ OK ] Guest mode DISABLED. Profile wiped." << endl;
		}
	}
	else if (ex_c == "ls") {
		vector<string> filenames;
		for (const auto& entry : fs::directory_iterator(CurrentPath)) {
			filenames.push_back(entry.path().filename().string());
		}
		sort(filenames.begin(), filenames.end());

		int count = 0;
		const int columns = 4;
		const int width = 25;
		const int max_name_len = width - 2;

		cout << "Contents of the \"" << CurrentPath << "\" folder:" << endl;

		for (const auto& filename : filenames) {
			string display_name = filename;
			if (display_name.length() > max_name_len) {
				display_name = display_name.substr(0, max_name_len - 3) + "...";
			}

			cout << left << setw(width) << display_name;
			if (++count % columns == 0) {
				cout << endl;
			}
		}

		if (count % columns != 0) {
			cout << endl;
		}

	}
	else if (ex_c == "cd") {
		string newPath;
		cout << "Enter path: ";
		getline(cin, newPath);
		newPath = trim(newPath);
		if (!newPath.empty()) {
			if (SetCurrentDirectoryA(newPath.c_str())) {
				char buf[MAX_PATH];
				DWORD len = GetCurrentDirectoryA(MAX_PATH, buf);
				if (len > 0 && len < MAX_PATH) {
					CurrentPath = string(buf, len);
				}
				cout << "[ OK ] Directory changed to " << CurrentPath << endl;
			}
			else {
				PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
				cout << "[ ERROR ] Invalid path." << endl;
			}
		}
	}
	else if (ex_c == "cat") {
		if (IsGuest() && CurrentPath.find(userHome) == string::npos) {
			cout << "Guests aren't permitted to view the contents of files in this folder" << endl;
			return;
		}
		string targetFile;
		cout << "Enter filename: ";
		getline(cin, targetFile);
		targetFile = trim(targetFile);
		if (isRestForGuest(targetFile)) {
			cout << "'..' and ':' are forbidden for guests" << endl;
			return;
		}
		if (fileExists(targetFile)) {
			cout << readFile(targetFile) << endl;
		}
		else {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] File not found." << endl;
		}
	}
	else if (ex_c == "auth") {
		while (true) {
			clearScreen();
			string u_in, p_in;
			cout << "Username: ";
			getline(cin, u_in);
			if (u_in.empty()) return;
			cout << "Password: ";
			char ch;
			while ((ch = _getch()) != '\r') {
				if (ch == '\b') {
					if (!p_in.empty()) {
						p_in.pop_back();
						cout << "\b \b";
					}
				}
				else {
					p_in += ch;
					cout << '*';
				}
			}
			cout << endl;
			clearScreen();
			if (u_in == "BarOS AUTHORITY\\SYSTEM") u_in = "SYSTEM";
			if (LSASS("CheckPassNoLog", nullptr, u_in, p_in) == SUCCESS_CHECK_PASSWORD) {
				if (!NotDefined()) arslogon("logoutRequest", "", "");
			}
			arslogon("authorization", u_in, p_in);
			if (SuccessAuth) break;
		}
		interfaceScreen();
	}
	else if (ex_c == "anonymous") {
		cout << "This command is dangerous, and once it has been executed, no other commands will be available to you!" << endl;
		cout << "Type YES to continue: ";
		string confirm;
		getline(cin, confirm);
		confirm = trim(confirm);
		if (confirm == "YES") {
			arslogon("logoutRequest", "", "");
			userHome = rootPath;
			CurrentPath = rootPath;
			SetCurrentDirectoryA(rootPath.c_str());
			Token.sid = "";
			Token.privilege = PRIV_NONE;
			core("cls");
		}
		else {
			cout << "Canceled." << endl;
		}
	}
	else if (ex_c == "autorun") {
		string autorunCmd;
		cout << "Command to autorun: ";
		getline(cin, autorunCmd);
		autorunCmd = trim(autorunCmd);
		if (autorunCmd.empty()) {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Command can't be empty." << endl;
			return;
		}
		writeFile(userHome + "\\autorun.txt", autorunCmd);
		writeLog("AUTORUN_SET: " + autorunCmd + " BY " + currentUser, "INFO");
		cout << "[ OK ] Autorun set: " << autorunCmd << endl;
	}
	else if (ex_c == "mkdir") {
		if (IsGuest() && CurrentPath.find(userHome) == string::npos) {
			cout << "Guests aren't permitted to create files in this folder" << endl;
			return;
		}
		string folderName;
		cout << "Enter folder name: ";
		getline(cin, folderName);
		folderName = trim(folderName);
		if (isRestForGuest(folderName)) {
			cout << "'..' and ':' are forbidden for guests" << endl;
			return;
		}
		if (isProtectedPath(folderName) && GetSID() != "S-7-0-18") {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Access denied: 'Settings And System Files' is protected." << endl;
			return;
		}
		if (fs::create_directory(folderName)) {
			cout << "[ OK ] Folder created." << endl;
		}
		else {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Failed to create folder." << endl;
		}
	}
	else if (ex_c == "report") {
		cout << "[ WAIT ] Generating HTML Report..." << endl;
		string reportPath = rootPath + "\\Report.html";
		ofstream report(reportPath);
		if (!report.is_open()) {
			cout << "[ ERROR ] Failed to create report file." << endl;
			return;
		}
		string k;
		LSASS("readSAM", &k, "", "");
		report << "<html><body style='background:#111;color:#0f0;font-family:monospace'>" << endl;
		report << "<h1>" << getOSName() << " - SYSTEM REPORT</h1>" << endl;
		report << "<hr>" << endl;
		report << "<p>Build: " << currentBuild << "</p>" << endl;
		report << "<p>Kernel: BarOS " << VersionBarOSkrnl << "</p>" << endl;
		report << "<p>Active User: " << currentUser << "</p>" << endl;
		report << "<p>Safe Mode: " << safeMode << "</p>" << endl;
		report << "<h2>Registered Users:</h2><pre>" << endl;
		report << k << endl;
		report << "</pre>" << endl;
		report << "<h2>System Log (last 50 lines):</h2><pre>" << endl;
		string log = readFile(logPath);
		istringstream iss(log);
		string line;
		vector<string> lines;
		while (getline(iss, line)) lines.push_back(line);
		int start = max(0, (int)lines.size() - 50);
		for (int i = start; i < (int)lines.size(); i++) {
			report << lines[i] << endl;
		}
		report << "</pre></body></html>" << endl;
		report.close();
		writeLog("REPORT_GENERATED", "INFO");
		cout << "[ OK ] Report generated: " << reportPath << endl;
		string cmd = "start \"\" \"" + reportPath + "\"";
		system(cmd.c_str());
	}
	else if (ex_c == "nano") {
		if (IsGuest() && CurrentPath.find(userHome) == string::npos) {
			cout << "Guests aren't permitted to modify files in this folder" << endl;
			return;
		}
		string filename, line, statusMsg;
		cout << "File to open: ";
		getline(cin, filename);
		if (filename.empty()) return;

		if (isRestForGuest(filename)) {
			cout << "'..' and ':' are forbidden for guests" << endl;
			return;
		}

		if (isProtectedPath(filename) && GetSID() != "S-7-0-18") {
			if (allownanosyschange && (IsAdmin() || IsSystem())) {}
			else {
				PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
				cout << "[ ERROR ] Access denied: 'Settings And System Files' is protected." << endl;
				return;
			}
		}

		vector<string> lines;
		stringstream ss(readFile(filename));
		while (getline(ss, line)) {
			if (!line.empty() && line.back() == '\r') line.pop_back();
			lines.push_back(line);
		}
		if (lines.empty()) lines.push_back("");

		int cx = 0, cy = 0, rowOff = 0;
		bool dirty = 0;
		clearScreen();

		while (true) {
			CONSOLE_SCREEN_BUFFER_INFO csbi;
			GetConsoleScreenBufferInfo(hOriginalBuffer, &csbi);
			int cols = csbi.srWindow.Right - csbi.srWindow.Left + 1;
			int textRows = (csbi.srWindow.Bottom - csbi.srWindow.Top + 1) - 4;

			if (cy < rowOff) rowOff = cy;
			if (cy >= rowOff + textRows) rowOff = cy - textRows + 1;

			auto pad = [&](string s) { s.resize(cols, ' '); return s; };

			CONSOLE_CURSOR_INFO curInfo = { 1, FALSE };
			SetConsoleCursorInfo(hOriginalBuffer, &curInfo);
			SetConsoleCursorPosition(hOriginalBuffer, { 0, 0 });

			cout << pad("  [ ArsNano ]   File: " + filename + (dirty ? " [Modified]" : "")) << string(cols, '-');
			for (int i = 0; i < textRows; i++)
				cout << pad(i + rowOff < (int)lines.size() ? lines[i + rowOff] : "~");
			cout << pad(statusMsg) << pad(" ^O Save  |  ^X Exit  |  Home/End  |  Arrows Move");

			SetConsoleCursorPosition(hOriginalBuffer, { (SHORT)cx, (SHORT)(cy - rowOff + 2) });
			curInfo.bVisible = TRUE;
			SetConsoleCursorInfo(hOriginalBuffer, &curInfo);

			statusMsg.clear();
			int c = readKey();

			if (c == 24) {
				if (!dirty) break;
				statusMsg = "Unsaved! Press Ctrl+X again to quit without saving.";
				dirty = 0;
			}
			else if (c == 15) {
				string out;
				for (size_t i = 0; i < lines.size(); i++)
					out += lines[i] + (i + 1 < lines.size() ? "\r\n" : "");
				writeFile(filename, out);
				dirty = 0;
				statusMsg = "[ Saved " + to_string(lines.size()) + " lines ]";
			}
			else if (c == '\r') {
				lines.insert(lines.begin() + cy + 1, lines[cy].substr(cx));
				lines[cy].erase(cx);
				cy++; cx = 0; dirty = 1;
			}
			else if (c == 8 && (cx > 0 || cy > 0)) {
				if (cx > 0) lines[cy].erase(--cx, 1);
				else {
					cx = (int)lines[--cy].size();
					lines[cy] += lines[cy + 1];
					lines.erase(lines.begin() + cy + 1);
				}
				dirty = 1;
			}
			else if (c == DEL && (cx < (int)lines[cy].size() || cy + 1 < (int)lines.size())) {
				if (cx < (int)lines[cy].size()) lines[cy].erase(cx, 1);
				else {
					lines[cy] += lines[cy + 1];
					lines.erase(lines.begin() + cy + 1);
				}
				dirty = 1;
			}
			else if (c == '\t') { lines[cy].insert(cx, 4, ' '); cx += 4; dirty = 1; }
			else if (c == HOME) cx = 0;
			else if (c == END)  cx = (int)lines[cy].size();
			else if (c == UP && cy > 0) cy--;
			else if (c == DOWN && cy + 1 < (int)lines.size()) cy++;
			else if (c == LEFT) {
				if (cx > 0) cx--;
				else if (cy > 0) cx = (int)lines[--cy].size();
			}
			else if (c == RIGHT) {
				if (cx < (int)lines[cy].size()) cx++;
				else if (cy + 1 < (int)lines.size()) { cy++; cx = 0; }
			}
			else if ((c >= 32 && c <= 126) || (c >= 128 && c <= 255)) {
				lines[cy].insert(cx++, 1, (char)c);
				dirty = 1;
			}

			if (cx > (int)lines[cy].size()) cx = (int)lines[cy].size();
		}
		clearScreen();
	}
	else if (ex_c == "touch") {
		if (IsGuest() && CurrentPath.find(userHome) == string::npos) {
			cout << "Guests aren't permitted to create folders within this folder" << endl;
			return;
		}
		string touchFile;
		cout << "Enter filename: ";
		getline(cin, touchFile);
		touchFile = trim(touchFile);
		if (isRestForGuest(touchFile)) {
			cout << "'..' and ':' are forbidden for guests" << endl;
			return;
		}
		if (isProtectedPath(touchFile) && GetSID() != "S-7-0-18") {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Access denied: 'Settings And System Files' is protected." << endl;
			return;
		}
		if (fileExists(touchFile)) {
			cout << "[ ERROR ] File exists. Overwrite? (Y/N): ";
			char c = _getch();
			cout << c << endl;
			if (toupper(c) == 'Y') writeFile(touchFile, "");
		}
		else {
			writeFile(touchFile, "");
			cout << "[ OK ] File created." << endl;
		}
	}
	else if (ex_c == "cp") {
		string src, dst;
		cout << "Source file: ";
		getline(cin, src);
		src = trim(src);
		cout << "Destination file: ";
		getline(cin, dst);
		dst = trim(dst);
		if ((isProtectedPath(src) || isProtectedPath(dst)) && GetSID() != "S-7-0-18") {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Access denied: 'Settings And System Files' is protected." << endl;
			return;
		}
		try {
			if (fs::copy_file(src, dst)) {
				cout << "[ OK ] Copied." << endl;
			}
			else {
				PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
				cout << "[ ERROR ] Copy failed." << endl;
			}
		}
		catch (...) {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Copy failed." << endl;
		}
	}
	else if (ex_c == "mv") {
		string src, dst;
		cout << "Source file: ";
		getline(cin, src);
		src = trim(src);
		cout << "Destination file: ";
		getline(cin, dst);
		dst = trim(dst);
		if ((isProtectedPath(src) || isProtectedPath(dst)) && GetSID() != "S-7-0-18") {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Access denied: 'Settings And System Files' is protected." << endl;
			return;
		}
		if (MoveFileA(src.c_str(), dst.c_str())) {
			cout << "[ OK ] Moved." << endl;
		}
		else {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Move failed." << endl;
		}
	}
	else if (ex_c == "rm") {
		if (IsGuest() && CurrentPath.find(userHome) == string::npos) {
			cout << "Guests aren't permitted to delete files in this folder" << endl;
			return;
		}
		string targetFile;
		cout << "File or directory to delete: ";
		getline(cin, targetFile);
		targetFile = trim(targetFile);
		if (isRestForGuest(targetFile)) {
			cout << "'..' and ':' are forbidden for guests" << endl;
			return;
		}

		if (isProtectedPath(targetFile) && GetSID() != "S-7-0-18") {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Access denied: 'Settings And System Files' is protected." << endl;
			return;
		}

		if (fs::is_regular_file(targetFile)) {
			if (fs::remove(targetFile)) {
				cout << "[ OK ] Deleted." << endl;
			}
			else {
				PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
				cout << "[ ERROR ] Delete failed." << endl;
			}
		}
		else if (fs::is_directory(targetFile)) {
			if (fs::remove_all(targetFile)) {
				cout << "[ OK ] Deleted." << endl;
			}
			else {
				PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
				cout << "[ ERROR ] Delete failed." << endl;
			}
		}
		else {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Delete failed." << endl;
		}
	}
	else if (ex_c == "ren") {
		string oldName, newName;
		cout << "Old name: ";
		getline(cin, oldName);
		oldName = trim(oldName);
		cout << "New name: ";
		getline(cin, newName);
		newName = trim(newName);
		if (isProtectedPath(oldName) && GetSID() != "S-7-0-18") {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Access denied: 'Settings And System Files' is protected." << endl;
			return;
		}
		if (rename(oldName.c_str(), newName.c_str()) == 0) {
			cout << "[ OK ] Renamed." << endl;
		}
		else {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Rename failed." << endl;
		}
	}
	else if (ex_c == "echo") {
		string text;
		cout << "Enter text: ";
		getline(cin, text);
		cout << text << endl;
	}
	else if (ex_c == "confeditor") {
		string AUTORUN = to_string(autorun);
		string LOGOUTTIMEOUT = to_string(logoutTimeout);
		auto sanitize = [](string& s, string def) {
			if (s.empty()) { s = def; return; }
			for (char c : s) {
				if ((unsigned char)c < 32 && c != '\n' && c != '\r') {
					s = def;
					return;
				}
			}
			};

		sanitize(LOGOUTTIMEOUT, "60");
		sanitize(defaultuserHome, defaultuserHome);
		sanitize(color_user, color_user);
		sanitize(AUTORUN, "1");
		cout << "[ SECURITY ] Press enter." << endl;
		if (cin.peek() == EOF || cin.peek() == '\n') cin.ignore();
		cin.ignore(cin.rdbuf()->in_avail(), '\n');
		if (cin.peek() == '\n') cin.ignore();
		string input;
		cout << "Enter a new logout timeout (or Enter to skip): ";
		input.clear();
		if (getline(cin, input)) {
			string t = trim(input);
			if (!t.empty()) LOGOUTTIMEOUT = t;
		}
		cout << "Enter new Default Home (or Enter to skip): ";
		input.clear();
		if (getline(cin, input)) {
			string t = trim(input);
			if (!t.empty()) defaultuserHome = t;
		}
		cout << "Enter new color (or Enter to skip): ";
		input.clear();
		if (getline(cin, input)) {
			string t = trim(input);
			if (!t.empty()) color_user = t;
		}
		cout << "Enter new autorun enable/disable (0 - disabled, 1 - enabled) (or Enter to skip): ";
		input.clear();
		if (getline(cin, input)) {
			string t = trim(input);
			if (!t.empty()) AUTORUN = t;
		}

		if (LOGOUTTIMEOUT.empty()) LOGOUTTIMEOUT = "60";
		if (defaultuserHome.empty()) defaultuserHome = userHome;
		if (color_user.empty()) color_user = "1f";
		if (AUTORUN.empty()) AUTORUN = "1";
		if (color_user.length() > 2) color_user = "1f";
		if (AUTORUN.length() > 1) AUTORUN = "1";
		if (LOGOUTTIMEOUT.length() > 4) LOGOUTTIMEOUT = "60";
		try {
			autorun = stoi(AUTORUN);
			logoutTimeout = stoi(LOGOUTTIMEOUT);
		}
		catch (...) {
			autorun = 1;
			logoutTimeout = 60;
		}

		stringstream config;
		config << "LOGOUT_TIMEOUT=" << logoutTimeout << endl;
		config << "USER_DEFAULT_HOME=" << defaultuserHome << endl;
		config << "COLOR=" << color_user << endl;
		config << "ENABLE_AUTORUN=" << autorun << endl;
		writeFile(ConfigPath, config.str());
		cout << "[ DONE ] user config updated." << endl;
	}
	else if (ex_c == "switchtosession0") {
		if (!hSession0Buffer || hSession0Buffer == INVALID_HANDLE_VALUE) {
			cout << "CRITICAL ERROR: This command is currently unavailable." << endl;
			return;
		}
		cout << "You are given 1 minute to view the message." << endl;
		pause();
		SetConsoleActiveScreenBuffer(hSession0Buffer);
		Sleep(60000);
		SetConsoleActiveScreenBuffer(hOriginalBuffer);
		cout << endl;
		return;
	}
	else if (ex_c == "game.bsodrunner") BSOD_Runner();
	else if (ex_c == "reset") {
		cout << "WARNING: This will delete ALL users and reset system to defaults. " << endl;
		cout << "Type YES to continue: ";
		string confirm;
		getline(cin, confirm);
		confirm = trim(confirm);
		if (confirm == "YES") {
			startupRepair();
			CurrentPath = rootPath;
			SetCurrentDirectoryA(CurrentPath.c_str());
			try {
				fs::path pathToRemove = rootPath + "\\Users";
				if (fs::exists(pathToRemove)) {
					fs::remove_all(pathToRemove);
				}
				cout << "[ OK ] System reset completed. Shutting Down..." << endl;
			}
			catch (const fs::filesystem_error&) {
				bsod("");
			}
			Sleep(3000);
			fastBoot = 0;
			arsinit("shutdown");
		}
		else {
			cout << "Canceled." << endl;
		}
	}
	else if (ex_c == "shutdown") {
		if (NotDefined()) fastBoot = 0;
		arslogon("logoutRequest", "", "");
		arsinit("shutdown");
	}
	else if (ex_c == "hibernate") {
		BarOSkrnl("hibernate");
	}
	else if (ex_c == "reboot") {
		arslogon("logoutRequest", "", "");
		arsinit("reboot");
	}
	else if (ex_c == "lock") {
		acpiRequest = 0;
		arslogon("logoutRequest", "", "");
		throw SessionEnd{ 0 };
	}
	else if (ex_c == "bsod") bsod("666");
	else if (ex_c == "wait_mode") arslogon("waitMode", "", "");
	else if (ex_c == "adduser") {
		string nu, np;
		cout << "Username: ";
		getline(cin, nu);
		nu = trim(nu);
		if (nu == "SYSTEM" || nu == "BarOS AUTHORITY\\SYSTEM" || nu == "SYSTEM ADMINISTRATOR" || nu.find("LogonAuthorityUser") != string::npos || nu == "Default") {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Reserved username." << endl;
			return;
		}
		string user_exists;
		LSASS("readSAM", &user_exists, "", "");
		if (user_exists.find(nu + " =") != string::npos) {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] User already exists." << endl;
			return;
		}
		cout << "Password (can be left blank): ";
		char ch;
		while ((ch = _getch()) != '\r') {
			if (ch == '\b') {
				if (!np.empty()) {
					np.pop_back();
					cout << "\b \b";
				}
			}
			else {
				np += ch;
				cout << '*';
			}
		}
		cout << endl;

		string hash = calculateHash(np);
		LSASS("appendSAM", nullptr, "", nu + " = " + hash + "\n");
		fs::create_directories(usersRoot + "\\" + nu);
		fs::copy(HomeDefault, usersRoot + "\\" + nu, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
		writeLog("NEW_USER_CREATED: " + nu, "INFO");
		cout << "[ OK ] User created." << endl;
	}
	else if (ex_c == "deluser") {
		string du;
		cout << "Enter username: ";
		getline(cin, du);
		du = trim(du);
		if (du == "SYSTEM" || du == "SYSTEM ADMINISTRATOR") {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Restricted." << endl;
			return;
		}

		LSASS("delSAM", nullptr, du, "");
		RemoveDirectoryA((usersRoot + "\\" + du).c_str());
		cout << "[ OK ] User removed." << endl;
	}
	else if (ex_c == "passwd") {
		if (IsSystem() || IsService() || IsGuest()) {
			cout << "Cannot change this account's password." << endl;
			return;
		}
		string old, new1, new2;
		cout << "Current password: ";
		char ch;
		while ((ch = _getch()) != '\r') {
			if (ch == '\b') {
				if (!old.empty()) {
					old.pop_back();
					cout << "\b \b";
				}
			}
			else { old += ch; cout << '*'; }
		}
		cout << endl;

		DWORD resLSASS = LSASS("CheckPass", nullptr, currentUser, old);

		if (resLSASS == SUCCESS_CHECK_PASSWORD) {
		}
		else {
			PlaySoundA("SystemHand", NULL, SND_ALIAS | SND_ASYNC);
			cout << "[ ERROR ] Password incorrect." << endl;
			pause();
			return;
		}

		cout << "New password: ";
		while ((ch = _getch()) != '\r') {
			if (ch == '\b') {
				if (!new1.empty()) {
					new1.pop_back();
					cout << "\b \b";
				}
			}
			else { new1 += ch; cout << '*'; }
		}
		cout << endl;

		cout << "Confirm: ";
		while ((ch = _getch()) != '\r') {
			if (ch == '\b') {
				if (!new2.empty()) {
					new2.pop_back();
					cout << "\b \b";
				}
			}
			else { new2 += ch; cout << '*'; }
		}
		cout << endl;

		if (new1 != new2) {
			cout << "Passwords don't match." << endl;
			return;
		}

		// Update kernel
		string kernel;
		LSASS("readSAM", &kernel, "", "");
		string displayName = currentUser;

		istringstream iss(kernel);
		string line, newKernel;
		while (getline(iss, line)) {
			if (line.find(displayName + " =") == 0 || line.find(displayName + "=") == 0) {
				newKernel += displayName + " = " + calculateHash(new1) + "\n";
			}
			else {
				newKernel += line + "\n";
			}
		}
		LSASS("writeSAM", nullptr, "", newKernel);
		cout << "[ OK ] Password changed." << endl;
	}
	else if (ex_c == "restore-point") {
		ensureDirectories();
		if (!dirExists(restoreRoot)) fs::create_directories(restoreRoot);

		string rpName = "RP_" + getCurrentDateTime();
		for (auto& c : rpName) if (c == ' ' || c == ':') c = '_';

		string rpDir = restoreRoot + "\\" + rpName;
		fs::create_directories(rpDir);
		fs::copy_file(SAMPath, rpDir + "\\SAM", fs::copy_options::overwrite_existing);
		fs::copy_file(regPath, rpDir + "\\REG.cfg", fs::copy_options::overwrite_existing);
		fs::copy_file(logPath, rpDir + "\\system.log", fs::copy_options::overwrite_existing);

		writeLog("RESTORE_POINT_CREATED: " + rpName, "INFO");
		cout << "[ OK ] Restore point created: " << rpName << endl;
	}
	else if (ex_c == "restore") {
		restoreMenu();
	}
	else if (ex_c == "backup") {
		string backupDir = rootPath + "\\Backup";
		if (fs::exists(backupDir)) {
			fs::remove_all(backupDir);
		}
		fs::create_directories(backupDir);
		for (const auto& entry : fs::directory_iterator(rootPath)) {
			string name = entry.path().filename().string();
			if (name != "Backup") {
				if (entry.is_directory()) {
					fs::copy(entry.path(), backupDir + "\\" + name, fs::copy_options::recursive);
				}
				else {
					fs::copy_file(entry.path(), backupDir + "\\" + name, fs::copy_options::overwrite_existing);
				}
			}
		}
		writeLog("SYSTEM_BACKUP_EXECUTED", "INFO");
		cout << "[ OK ] Backup created." << endl;
	}
	else if (ex_c == "backup-restore") {
		imageRecovery();
	}
	else if (ex_c == "sfc") {
		cout << "[ SYSTEM ] Beginning system file check..." << endl;
		bool errors = false;
		if (!fileExists(bcdPath)) { cout << "[ FAIL ] BCD MISSING" << endl; errors = true; }
		else cout << "[ OK ] BCD" << endl;
		if (!fileExists(SAMPath)) { cout << "[ FAIL ] SAM MISSING" << endl; errors = true; }
		else cout << "[ OK ] SAM" << endl;
		if (!fileExists(regPath)) { cout << "[ FAIL ] REG.cfg MISSING" << endl; errors = true; }
		else cout << "[ OK ] REG.cfg" << endl;

		if (errors) {
			cout << "[ WARN ] Integrity violations found. Repair? (Y/N): ";
			char c = _getch();
			cout << c << endl;
			if (toupper(c) == 'Y') startupRepair();
		}
		else {
			cout << "[ DONE ] All system files healthy." << endl;
		}
	}
	else if (ex_c == "sysinfo") {
		clearScreen();
		cout << "======================================================================================================================" << endl;
		cout << "                                                ARSLANIUS SYSTEM INFORMATION" << endl;
		cout << "======================================================================================================================" << endl;
		cout << endl;
		cout << "[USER]" << endl;
		cout << "  Current User        : " << currentUser << endl;
		cout << "  Home                : " << userHome << endl;
		cout << "  Path                : " << CurrentPath << endl;
		cout << "  Your Protected ID   : " << threadSMSSid << endl;
		cout << "  Your SID            : " << GetSID() << endl;
		cout << endl;
		cout << "[SYSTEM]" << endl;
		cout << "  OS Name       : " << getOSName() << endl;
		cout << "  Build         : " << currentBuild << endl;
		cout << "  Kernel        : BarOS " << VersionBarOSkrnl << endl;
		cout << "  Uptime        : " << getUptime() << endl;
		cout << "  Safe Mode     : " << safeMode << endl;
		cout << "  Boot count    : " << bootcount << endl;
		cout << "  Successful    : " << successfulboot << endl;
		cout << endl;
		cout << "[SECURITY]" << endl;
		cout << "  LSASS         : " << (sam_loaded ? "LOADED" : "NOT LOADED") << endl;
		cout << "  SAM cache     : " << sam_cache.size() << " bytes" << endl;
		cout << endl;
		cout << "[SERVICES]" << endl;
		cout << "  BarOS SERVICE\\SysPulse               : " << (isSysPulseActive ? "ONLINE" : "OFFLINE") << endl;
		cout << "  BarOS SERVICE\\TrustedInstaller       : " << (isTrustedInsActive ? "ONLINE" : "OFFLINE") << endl;
		cout << "  BarOS SERVICE\\NetMonitor             : " << (isNetMonitorActive ? "ONLINE" : "OFFLINE") << endl;
		cout << "  BarOS SERVICE\\ARSUpdate              : " << (isARSUpdateActive ? "ONLINE" : "OFFLINE") << endl;
		cout << "  BarOS SERVICE\\MemoryGuard            : " << (isMemGuardActive ? "ONLINE" : "OFFLINE") << endl;
		cout << "  BarOS SERVICE\\LSASSSecurityChecker   : " << (isLSCActive ? "ONLINE" : "OFFLINE") << endl;
		pause();
	}
	else if (ex_c == "reboot_to_recovery") {
		recoveryRequest = 1;
		arslogon("logoutRequest", "", "");
		arsinit("reboot");
	}
	else if (ex_c == "edit") {
		string ef, et;
		cout << "File: ";
		getline(cin, ef);
		ef = trim(ef);
		cout << "Text: ";
		getline(cin, et);
		appendFile(ef, et + "\n");
	}
	else if (ex_c == "bcdedit") {
		cout << "Enter new timeout (or Enter to skip): ";
		string input;
		getline(cin, input);
		input = trim(input);
		if (!input.empty()) bootTimeout = stoi(input);

		cout << "Enter Default Mode (ex: 1): ";
		getline(cin, input);
		input = trim(input);
		if (!input.empty()) defaultMode = stoi(input);

		cout << "Enter value DRIVER_LOAD_OFF (ex: 0): ";
		getline(cin, input);
		input = trim(input);
		if (!input.empty()) {
			if (input == "false" || input == "0") {
				DriverloadOFF = false;
			}
			else if (input == "true" || input >= "1") {
				DriverloadOFF = true;
			}
			else {
				DriverloadOFF = DriverloadOFF;
			}
		}

		saveBCD();
		cout << "[ DONE ] Configuration saved." << endl;
	}
	else if (ex_c == "bcdboot") {
		saveBCD();
		cout << "[ OK ] BCD created." << endl;
	}
	else if (ex_c == "regedit") {
		string ENABLELUA = to_string(enableLua);
		string ENABLEANON = to_string(EnableAnonymousLogin);
		auto sanitize = [](string& s, string def) {
			if (s.empty()) { s = def; return; }
			for (char c : s) {
				if ((unsigned char)c < 32 && c != '\n' && c != '\r') {
					s = def;
					return;
				}
			}
			};

		sanitize(systemColor, "0e");
		sanitize(adminColor, "4f");
		sanitize(userColor, "1f");
		sanitize(adminUser, "");
		sanitize(ENABLELUA, "1");
		sanitize(ENABLEANON, "1");
		cout << "[ SECURITY ] Press enter." << endl;
		if (cin.peek() == EOF || cin.peek() == '\n') cin.ignore();
		cin.ignore(cin.rdbuf()->in_avail(), '\n');
		if (cin.peek() == '\n') cin.ignore();
		string input;
		cout << "Enter new system color (or Enter to skip): ";
		input.clear();
		if (getline(cin, input)) {
			string t = trim(input);
			if (!t.empty()) systemColor = t;
		}
		cout << "Enter new admin color (or Enter to skip): ";
		input.clear();
		if (getline(cin, input)) {
			string t = trim(input);
			if (!t.empty()) adminColor = t;
		}
		cout << "Enter new user color (or Enter to skip): ";
		input.clear();
		if (getline(cin, input)) {
			string t = trim(input);
			if (!t.empty()) userColor = t;
		}
		cout << "Enter new admin user (or Enter to skip): ";
		input.clear();
		if (getline(cin, input)) {
			string t = trim(input);
			if (!t.empty()) adminUser = t;
			if (adminUser == "GUEST") adminUser = "";
		}
		cout << "Enter new value EnableLUA (or Enter to skip): ";
		input.clear();
		if (getline(cin, input)) {
			string t = trim(input);
			if (!t.empty()) ENABLELUA = t;
		}
		cout << "Enter a new value for ENABLE_ANON_LOGIN (or Enter to skip): ";
		input.clear();
		if (getline(cin, input)) {
			string t = trim(input);
			if (!t.empty()) ENABLEANON = t;
		}
		if (systemColor.empty()) systemColor = "0e";
		if (adminColor.empty()) adminColor = "4f";
		if (userColor.empty()) userColor = "1f";
		if (ENABLELUA.empty()) ENABLELUA = "1";
		if (ENABLEANON.empty()) ENABLEANON = "1";
		if (systemColor.length() > 2) systemColor = "0e";
		if (adminColor.length() > 2) adminColor = "4f";
		if (userColor.length() > 2) userColor = "1f";
		if (ENABLELUA.length() > 1) ENABLELUA = "1";
		if (ENABLEANON.length() > 1) ENABLEANON = "1";
		try {
			enableLua = stoi(ENABLELUA);
			EnableAnonymousLogin = stoi(ENABLEANON);
		}
		catch (...) {
			enableLua = 1;
			EnableAnonymousLogin = 1;
		}

		stringstream reg;
		reg << "SYSTEM_COLOR=" << systemColor << endl;
		reg << "ADMIN_COLOR=" << adminColor << endl;
		reg << "USER_COLOR=" << userColor << endl;
		reg << "ENABLE_LUA=" << enableLua << endl;
		reg << "LOCKDOWN=0" << endl;
		reg << "ENABLE_ANON_LOGIN=" << EnableAnonymousLogin << endl;
		reg << "ADMIN_USER=" << adminUser << endl;
		reg << "SETUP=0" << endl;
		reg << "REG_VERSION=" << REG_VERSION << endl;
		writeFile(regPath, reg.str());
		cout << "[ DONE ] Registry updated." << endl;
	}
	else if (ex_c == "taskmgr") {
		int cpu = getrand(0, 15);
		cout << "[ CORE ] BarOS " << VersionBarOSkrnl << " (CPU: " << cpu << "%)" << endl;
		cout << "[ UPTIME ] " << getUptime() << endl;
	}
	else if (ex_c == "events") {
		string log = readFile(logPath);
		stringstream ss(log);
		string line;
		string filtered_log;

		while (getline(ss, line)) {
			if (line.find("WARNING:") != string::npos ||
				line.find("CRITICAL:") != string::npos ||
				line.find("AUDIT:") != string::npos) {
				filtered_log += line + "\n";
			}
		}
		if (trim(filtered_log).empty()) { cout << "There are no critical entries or warnings in the logs." << endl; return; }
		cout << filtered_log << endl;
	}
	else if (ex_c == "clean") {
		system("for /d %i in (NewFolder*) do rd /s /q \"%i\" 2>nul");
		cout << "[ OK ] Cleaned." << endl;
	}
	else if (ex_c == "alt+f4") {
		clearScreen();
		print_slow("bebebebebebebee", 75);
	}
	else if (ex_c == "notepad") {
		system("notepad.exe");
	}
	else if (ex_c == "calc") {
		string exp;
		size_t pos = 0;
		cout << "Enter your expression: ";
		getline(cin, exp);
		exp = trim(exp);
		if (exp.empty()) {
			cout << "ERROR: expression can't be empty." << endl;
			return;
		}
		double result = evaluateWithVars(exp, pos);
		cout << "result: " << formatDouble(result) << endl;
	}
	else if (ex_c == "old.calculator") {
		string calcPath = programsRoot + "\\Calc.bat";
		if (IsGuest() || !fileExists(calcPath)) { core("calc"); return; }
		string command = "start \"\" \"" + calcPath + "\"";
		system(command.c_str());
	}
	else if (ex_c == "ping") {
		cout << "Enter host: ";
		string host;
		getline(cin, host);
		host = trim(host);
		string cmd = "ping -n 4 " + host;
		if (cmd.find("&") != string::npos || cmd.find("|") != string::npos) {
			cout << "& and | are prohibited." << endl;
			return;
		}
		system(cmd.c_str());
	}
	else if (ex_c == "ipconfig") {
		system("ipconfig /all");
	}
	else if (ex_c == "arp") {
		system("arp -a");
	}
	else if (ex_c == "route") {
		system("route print");
	}
	else if (ex_c == "netstat") {
		system("netstat -an");
	}
	else if (ex_c == "nslookup") {
		system("nslookup");
	}
	else {
		auto it = driverCommands.find(ex_c);
		if (it != driverCommands.end()) {
			it->second(rest);
		}
		else {
			cout << "\"" << ex_c << "\" isn't recognized." << endl;
		}
	}
}

void shutdownScreen() {
	clearScreen();
	setColor("9f");
	cout << "\n\n\n\n\n\n\n\n\n                                               SHUTTING DOWN\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n";
	cout << "                                               " << getOSName() << endl;
	Sleep(3000);
	BarOSkrnl("ACPI");
}

// =====================================================================
// MAIN AND KERNEL
// =====================================================================

void AntiHack_BSOD() {
	bsod("6");
}

void AntiHack_CheckProcesses() {
	DWORD pids[1024], cb;
	if (!EnumProcesses(pids, sizeof(pids), &cb)) return;

	DWORD ourPid = GetCurrentProcessId();
	DWORD count = cb / sizeof(DWORD);

	for (DWORD i = 0; i < count; i++) {
		if (pids[i] == 0 || pids[i] == ourPid) continue;

		HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pids[i]);
		if (!hProc) continue;

		char name[MAX_PATH];
		if (GetModuleFileNameExA(hProc, NULL, name, MAX_PATH)) {
			string proc = name;
			transform(proc.begin(), proc.end(), proc.begin(), ::tolower);

			if (proc.find("cheat engine") != string::npos ||
				proc.find("cheatengine") != string::npos ||
				proc.find("cheat") != string::npos ||
				proc.find("ollydbg") != string::npos ||
				proc.find("x64dbg") != string::npos) {
				writeLog("SUSPICIOUS PROCESS DETECTED: " + proc, "CRITICAL");
				CloseHandle(hProc);
				AntiHack_BSOD();
				return;
			}
		}
		CloseHandle(hProc);
	}
}

DWORD WINAPI AntiHack_Thread(LPVOID) {
	HMODULE ntdll = GetModuleHandleA("ntdll.dll");
	typedef NTSTATUS(NTAPI* NtSetInformationThread_t)(HANDLE, ULONG, PVOID, ULONG);

	auto pNtSetInformationThread = (NtSetInformationThread_t)GetProcAddress(ntdll, "NtSetInformationThread");
	if (pNtSetInformationThread) {
		pNtSetInformationThread(GetCurrentThread(), 0x11, nullptr, 0);
	}

	if (ntdll) {
		pNtQueryInformationProcess = (NtQueryInformationProcess_t)GetProcAddress(ntdll, "NtQueryInformationProcess");
	}
	if (!pNtQueryInformationProcess) {
		AntiHack_BSOD();
	}

	int processCheckCounter = 0;
	ULONGLONG lastTick = GetTickCount64();

	while (g_AntiHackRunning) {
		ULONGLONG now = GetTickCount64();
		g_antiHackAlive = 1;
		if (IsDebuggerPresent()) AntiHack_BSOD();

		BOOL bRemoteDebugger = FALSE;
		CheckRemoteDebuggerPresent(GetCurrentProcess(), &bRemoteDebugger);
		if (bRemoteDebugger) AntiHack_BSOD();
		g_antiHackAlive = 1;

		if (pNtQueryInformationProcess) {
			DWORD64 debugPort = 0;
			pNtQueryInformationProcess(GetCurrentProcess(), ProcessDebugPort, &debugPort, sizeof(debugPort), nullptr);
			if (debugPort != 0) AntiHack_BSOD();
		}
		else {
			AntiHack_BSOD();
		}
		g_antiHackAlive = 1;

		BYTE* peb = (BYTE*)__readgsqword(0x60);
		if (peb) {
			BYTE beingDebugged = *(peb + 2);
			if (beingDebugged != 0) AntiHack_BSOD();

			DWORD ntGlobalFlag = *(DWORD*)(peb + 0xBC);
			if (ntGlobalFlag & 0x70) {
				AntiHack_BSOD();
			}
		}

		if (++processCheckCounter >= 2) {
			processCheckCounter = 0;
			AntiHack_CheckProcesses();
		}
		g_antiHackAlive = 1;
		if (now - lastTick > 2500) {
			AntiHack_BSOD();
		}
		lastTick = now;

		Sleep(500);
	}
	return 0;
}

void AntiHack_Init() {
	if (AntiHack_Active) { g_AntiHackRunning = 0; g_antiHackAlive = 1; Sleep(650); g_AntiHackRunning = 1; }
	AntiHack_Active = 1;
	g_hAntiHackThread = CreateThread(NULL, 0, AntiHack_Thread, NULL, 0, NULL);
}

void BarOSkrnl(string_view Kernel_mode) {
	if (Kernel_mode == "initPath") {
		HMODULE hMod = GetModuleHandleW(L"ntdll.dll");
		if (hMod) {
			RtlGetVersionPtr pRtlGetVersion = (RtlGetVersionPtr)GetProcAddress(hMod, "RtlGetVersion");

			if (pRtlGetVersion) {
				RTL_OSVERSIONINFOW osvi = { 0 };
				osvi.dwOSVersionInfoSize = sizeof(osvi);

				if (pRtlGetVersion(&osvi) == 0) {
					if (osvi.dwMajorVersion < 10) {
						cout << "Sorry, but ARSLANIUS requires Windows 10 or later to work :(" << endl;
						cout << endl;
						cout << "Do you want to download Windows 10? (If you select 'n', ARSLANIUS will offer VxKex NEXT)" << endl;
						cout << "Y/N: ";
						char choice = _getch();
						choice = tolower(choice);
						cout << choice << endl;

						switch (choice) {
						case 'y': {
							system("start \"\" https://www.microsoft.com/en-us/software-download/windows10"); break;
						}
						case 'n': {
							clearScreen();
							cout << "Maybe you want to download VxKex NEXT? (supports Windows 7, 8, and 8.1)" << endl;
							cout << "Y/N: ";
							choice = _getch();
							choice = tolower(choice);
							cout << choice << endl;
							switch (choice) {
							case 'y': {
								system("start \"\" https://github.com/YuZhouRen86/VxKex-NEXT"); break;
							}
							case 'n': {
								exit(0);
							}
							}
						}
						}
						exit(0);
					}
				}
			}
		}
		VersionBarOSkrnl = "26.0";
		char buffer[MAX_PATH];
		GetModuleFileNameA(NULL, buffer, MAX_PATH);
		string_view exePath(buffer);
		size_t lastSlash = exePath.find_last_of("\\/");
		rootPath = exePath.substr(0, lastSlash);
		if ((rootPath.length() == 2 || (rootPath.length() == 3 && rootPath[2] == '\\')) && isalpha(static_cast<unsigned char>(rootPath[0])) && rootPath[1] == ':') {
			rootPath = rootPath.substr(0, 2) + "\\ARSLANIUS";
			if (dirExists(rootPath)) rootPath = rootPath.substr(0, 2) + "\\ARSLANIUS_" + currentBuild;
			fs::create_directories(rootPath);
		}

		configRoot = rootPath + "\\Settings And System Files";
		SAMPath = configRoot + "\\SAM";
		usersRoot = rootPath + "\\Users";
		programsRoot = rootPath + "\\Programs";
		sysProf = configRoot + "\\systemprofile";
		sysServices = sysProf;
		HomeDefault = usersRoot + "\\Default";
		regPath = configRoot + "\\REG.cfg";
		logPath = configRoot + "\\system.log";
		bcdPath = configRoot + "\\BCD";
		restoreRoot = rootPath + "\\RestorePoints";
		if (!fileExists(SAMPath)) {
			string OldSAMPath = rootPath + "\\Settings And System Files" + "\\kernel.dll";
			if (fileExists(OldSAMPath)) {
				fs::rename(OldSAMPath, SAMPath);
			}
		}

		CurrentPath = sysProf;
		currentUser = "KERNEL";
		kernelStartTime = GetTickCount64();
		savedUptime = 0;
		AntiHack_Init();

		if (!dirExists(configRoot)) {
			bsod("1a");
		}
		return;
	}
	if (Kernel_mode == "loading") {
		loadBCD();
		loadRegistry();
		CurrentPath = sysProf;
		currentUser = "KERNEL";
		auto checkFileSize = [](string_view path, size_t maxSize, string_view bsodCode) -> bool {
			HANDLE hFile = CreateFileA(path.data(), GENERIC_READ, FILE_SHARE_READ,
				NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
			if (hFile != INVALID_HANDLE_VALUE) {
				LARGE_INTEGER fileSizelocal;
				if (GetFileSizeEx(hFile, &fileSizelocal)) {
					if (fileSizelocal.QuadPart > static_cast<LONGLONG>(maxSize)) {
						DWORD64 size = static_cast<DWORD64>(fileSizelocal.QuadPart);
						CloseHandle(hFile);
						fileSize = size;
						bsod(bsodCode.data());
						return false;
					}
				}
				CloseHandle(hFile);
			}
			return true;
			};

		if (!checkFileSize(SAMPath, MAX_KERNEL_SIZE, "10")) return;
		if (!checkFileSize(regPath, MAX_REGISTRY_SIZE, "11")) return;
		if (!checkFileSize(logPath, MAX_LOG_SIZE, "12")) return;

		if (!DriverloadOFF) {
			clearScreen();
			setColor("0f");
			g_api.register_command = register_driver_command;
			g_api.print = [](const char* text) { cout << text; };
			g_api.print_slow = [](const char* text, int delay) { print_slow(text, delay); };
			g_api.read_registry = [](const char* key) -> const char* {
				static string value;
				string content = readFile(regPath);
				istringstream iss(content);
				string line;
				while (getline(iss, line)) {
					size_t eq = line.find('=');
					if (eq != string::npos) {
						string k = trim(line.substr(0, eq));
						if (k == key) {
							value = trim(line.substr(eq + 1));
							return value.c_str();
						}
					}
				}
				value = "";
				return value.c_str();
				};
			g_api.write_registry = [](const char* key, const char* value) {
				string content = readFile(regPath);
				istringstream iss(content);
				string line, newContent;
				bool found = false;
				while (getline(iss, line)) {
					size_t eq = line.find('=');
					if (eq != string::npos) {
						string k = trim(line.substr(0, eq));
						if (k == key) {
							newContent += string(key) + "=" + value + "\n";
							found = true;
						}
						else {
							newContent += line + "\n";
						}
					}
					else {
						newContent += line + "\n";
					}
				}
				if (!found) {
					newContent += string(key) + "=" + value + "\n";
				}
				writeFile(regPath, newContent);
				};
			g_api.write_log = [](const char* message) { writeLog(message, "DRIVER"); };
			g_api.file_exists = [](const char* path) -> bool { return fileExists(path); };
			g_api.read_file = [](const char* path) -> const char* {
				static string content;
				content = readFile(path);
				return content.c_str();
				};
			g_api.write_file = [](const char* path, const char* content) {
				writeFile(path, content);
				};
			g_api.get_current_user = []() -> const char* {
				static string user;
				user = currentUser;
				return user.c_str();
				};
			g_api.clear_screen = []() { clearScreen(); };
			g_api.set_color = [](const char* color) { setColor(color); };
			g_api.pause = []() { pause(); };
			g_api.delete_registry = [](const char* key) {
				string content = readFile(regPath);
				istringstream iss(content);
				string line, newContent;
				while (getline(iss, line)) {
					size_t eq = line.find('=');
					if (eq != string::npos && trim(line.substr(0, eq)) == key) continue;
					newContent += line + "\n";
				}
				writeFile(regPath, newContent);
				};
			g_api.dir_exists = [](const char* path) -> bool { return dirExists(path); };
			g_api.append_file = [](const char* path, const char* content) { appendFile(path, content); };
			g_api.delete_file = [](const char* path) -> bool { return DeleteFileA(path); };
			g_api.create_directory = [](const char* path) -> bool { return CreateDirectoryA(path, NULL); };
			g_api.unregister_command = [](const char* name) {
				string cmd_name = name;
				transform(cmd_name.begin(), cmd_name.end(), cmd_name.begin(), ::tolower);
				driverCommands.erase(cmd_name);
				};
			g_api.execute_command = [](const char* cmd) { core(string(cmd)); };
			g_api.get_os_name = []() -> const char* {
				static string x = getOSName();
				return x.c_str();
				};
			g_api.get_build = []() -> const char* { return currentBuild.c_str(); };
			g_api.get_safe_mode = []() -> int { return safeMode; };
			g_api.shell_execute = [](const char* cmd) -> int { return system(cmd); };
			g_api.get_root_path = []() -> const char* { return rootPath.c_str(); };
			g_api.get_config_path = []() -> const char* { return configRoot.c_str(); };
			g_api.get_users_path = []() -> const char* { return usersRoot.c_str(); };
			g_api.get_drivers_path = []() -> const char* {
				static string dp = configRoot + "\\ServiceDriverRoot";
				return dp.c_str();
				};
			g_api.get_driver_home = [](const char* driver_name) -> const char* {
				static string home;
				home = configRoot + "\\ServiceDriverRoot\\" + driver_name;
				if (!dirExists(home)) {
					fs::create_directories(home);
					fs::create_directories(home + "\\logs");
				}
				return home.c_str();
				};
			g_api.calculate_hash = [](const char* input) -> const char* {
				static string hash;
				hash = calculateHash(input);
				return hash.c_str();
				};
			g_api.user_exists = [](const char* username) -> bool {
				string k;
				LSASS("readSAM", &k, "", "");
				string u = username;
				return k.find(u + " =") != string::npos || k.find(u + "=") != string::npos;
				};
			string driversRoot = configRoot + "\\Drivers";
			if (!dirExists(driversRoot)) {
				fs::create_directories(driversRoot);
				return;
			}

			driverCommands.clear();
			HMODULE hMods[1024];
			DWORD cbNeeded;
			if (EnumProcessModules(GetCurrentProcess(), hMods, sizeof(hMods), &cbNeeded)) {
				for (unsigned int i = 0; i < (cbNeeded / sizeof(HMODULE)); i++) {
					char modName[MAX_PATH];
					if (GetModuleFileNameA(hMods[i], modName, sizeof(modName))) {
						string_view name(modName);
						if (name.find(".asd") != string_view::npos) {
							FreeLibrary(hMods[i]);
						}
					}
				}
			}

			WIN32_FIND_DATAA fd;
			string searchPath = driversRoot + "\\*.asd";
			HANDLE hFind = FindFirstFileA(searchPath.c_str(), &fd);

			if (hFind == INVALID_HANDLE_VALUE) {
				return;
			}

			cout << endl << "[ BOOT MANAGER ] Loading drivers..." << endl;

			int loaded = 0, failed = 0;

			do {
				if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
					string driverPath = driversRoot + "\\" + fd.cFileName;

					HMODULE hMod = LoadLibraryA(driverPath.c_str());
					if (!hMod) {
						DWORD err = GetLastError();
						cout << "[ DRIVER ] " << fd.cFileName << " - FAILED (LoadLibrary error: " << err << ")" << endl;
						failed++;
						continue;
					}

					DriverInitFunc init = (DriverInitFunc)GetProcAddress(hMod, "asd_init");
					if (!init) {
						DWORD err = GetLastError();
						cout << "[ DRIVER ] " << fd.cFileName << " - FAILED (No asd_init, error: " << err << ")" << endl;
						FreeLibrary(hMod);
						failed++;
						continue;
					}

					cout << "[ DRIVER ] " << fd.cFileName << "..." << endl;
					try {
						int result = init(&g_api);

						if (result == BAROS_SUCCESS) {
							loaded++;
						}
						else if (result == BAROS_CRITICAL) {
							cout << "FAILED (BAROSSTATUS: CRITICAL)" << endl;
							FreeLibrary(hMod);
							failed++;
							pause();
							bsod("15");
						}
						else {
							cout << "FAILED (Init returned: " << result << ")" << endl;
							FreeLibrary(hMod);
							failed++;
						}
					}
					catch (...) {
						FreeLibrary(hMod);
						int x = getrand(0, 10);
						if (x < 5) bsod("16");
						else bsod("");
					}
				}
			} while (FindNextFileA(hFind, &fd));

			FindClose(hFind);

			cout << "[ BOOT MANAGER ] Drivers: " << loaded << " loaded, " << failed << " failed" << endl;
			pause();
		}
		return;
	}
	if (Kernel_mode == "ACPI") {
		isServicesRunning = false;
		if (acpiRequest == 1) {
			if (fastBoot) BarOSkrnl("hibernate");
			exit(0);
		}
		if (acpiRequest == 2) { g_AntiHackRunning = 0; Sleep(650); g_AntiHackRunning = 1; BarOSkrnl("initPath"); bootMenu(); }
		setColor("07");
		clearScreen();
		cout << "ERROR: CRITICAL ACPI ERROR" << endl;
		pause();
		bsod("16");
	}
	if (Kernel_mode == "dump") {
		string date = getCurrentDateTime();
		for (auto& c : date) if (c == ' ' || c == ':') c = '_';
		string dumpPath = configRoot + "\\Minidump" + "\\ARSLANIUS_" + date + ".dmp";
		fs::create_directories(configRoot + "\\Minidump");
		stringstream ss;
		int num = Token.privilege;
		string priv;
		string bsodcode;
		if (num == 0) priv = "ANONYMOUS";
		else if (num == 1) priv = "NETWORK SERVICE";
		else if (num == 2) priv = "LOCAL SERVICE";
		else if (num == 3) priv = "GUEST";
		else if (num == 4) priv = "USER";
		else if (num == 5) priv = "ADMINISTRATOR";
		else if (num == 6) priv = "SYSTEM";
		if (lastStopCode == "1225") bsodcode = "0x00001225a";
		else if (lastStopCode == "DIED") bsodcode = "CRITICAL_PROCESS_DIED";
		else if (lastStopCode == "666") bsodcode = "MANUAL_CRASH";
		else if (lastStopCode == "1a") bsodcode = "0x00000001a";
		else if (atoi(lastStopCode.c_str()) >= 10) bsodcode = "0x000000" + lastStopCode;
		else bsodcode = "0x0000000" + lastStopCode;
		ss << "======================================================================================================================" << endl;
		ss << "                                                   ARSLANIUS KERNEL CRASH DUMP" << endl;
		ss << "======================================================================================================================" << endl;
		ss << "Stop Code   : " << bsodcode << endl;
		ss << "Build       : " << currentBuild << endl;
		ss << "Uptime      : " << getUptime() << endl;
		ss << "Kernel      : BarOSkrnl " << VersionBarOSkrnl << endl;
		ss << "OS          : " << getOSName() << endl;
		ss << "User        : " << currentUser << endl;
		ss << "SID         : " << GetSID() << endl;
		ss << "Privilege   : " << priv << endl;
		ss << "Normal Boot : " << ((!rec && !earlycons && !safeMode && diagnostic == 0) ? "YES" : "NO") << endl;
		ss << "Service     : " << (IsService() ? "YES" : "NO") << endl;
		ss << "LSASS loaded: " << (sam_loaded ? "YES" : "NO") << endl;
		writeFile(dumpPath, ss.str());
		return;
	}
	if (Kernel_mode == "hibernate") {
		string hiberPath = configRoot + "\\hibernate.sys";
		if (fileExists(hiberPath)) fs::remove(hiberPath);
		stringstream ss;
		DWORD64 now = GetTickCount64();
		DWORD64 elapsed = savedUptime + (now - kernelStartTime);
		ss << "USER=" << currentUser << endl;
		ss << "USER_HOME=" << CurrentPath << endl;
		ss << "SAFE_MODE=" << safeMode << endl;
		ss << "REC=" << rec << endl;
		ss << "DIAG=" << diagnostic << endl;
		ss << "UPTIME=" << elapsed << endl;
		ss << "DATE=" << getCurrentDateTime() << endl;
		writeFile(hiberPath, ss.str());
		exit(0);
	}
	if (Kernel_mode == "resume") {
		if (fileExists(configRoot + "\\hibernate.sys")) {
			string hiberPath = configRoot + "\\hibernate.sys";

			ifstream hiber(hiberPath);
			string line;
			while (getline(hiber, line)) {
				size_t sep = line.find('=');
				if (sep == string::npos) continue;
				string key = line.substr(0, sep);
				string value = line.substr(sep + 1);

				if (value.empty()) continue;

				try {
					if (key == "USER") currentUser = value;
					else if (key == "USER_HOME") CurrentPath = value;
					else if (key == "SAFE_MODE") {
						if (value == "false" || value == "0") {
							safeMode = false;
						}
						else if (value == "true" || value >= "1") {
							safeMode = true;
						}
						else {
							safeMode = safeMode;
						}
					}
					else if (key == "REC") {
						if (value == "false" || value == "0") {
							rec = false;
						}
						else if (value == "true" || value >= "1") {
							rec = true;
						}
						else {
							rec = rec;
						}
					}
					else if (key == "DIAG") diagnostic = stoi(value);
					else if (key == "UPTIME") savedUptime = _strtoui64(value.c_str(), nullptr, 10);
				}
				catch (...) {
					continue;
				}
			}
		}
		else {
			arsinit("reboot");
		}
		setColor("0f");
		clearScreen();

		const string resumeFrames[] = {
		 "|          ...|",
		 "|         ... |",
		 "|        ...  |",
		 "|       ...   |",
		 "|      ...    |",
		 "|     ...     |",
		 "|    ...      |",
		 "|   ...       |",
		 "|  ...        |",
		 "| ...         |",
		 "|...          |",
		 "|..           |"
		};
		const int resumeFrameCount = 12;

		for (int i = 0; i < resumeFrameCount; i++) {
			string frame;
			HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
			SetConsoleCursorPosition(hConsole, COORD{ 0, 0 });
			frame += "======================================================================================================================  \n";
			frame += "                                                 ARSLANIUS BOOT MANAGER  \n";
			frame += "======================================================================================================================  \n";
			frame += "                                                  Resuming " + getOSName() + "...  \n\n";
			frame += "         Build: " + currentBuild + "  \n";
			frame += "         Kernel: BarOS " + VersionBarOSkrnl + "  \n";
			frame += "         (C) Armsoup 2026  \n\n";
			frame += "                                                     _____________  \n";
			frame += "                                                    " + resumeFrames[i] + "  \n";
			frame += "                                                     -------------  \n";

			cout << frame << flush;
			Sleep(230);
		}
		startRR3L();
		return;
	}
	if (Kernel_mode == "EARLY_LAUNCH_CONSOLE") {
		earlycons = 1;
		LSASS("CreateTokenNoPass", nullptr, "BarOS\\KERNEL", "");
		SMSS();
		return;
	}
	if (Kernel_mode == "reload") {
		string oldUser = currentUser;
		string oldPath = CurrentPath;
		string oldHome = userHome;
		BarOSkrnl("loading");
		CurrentPath = oldPath;
		currentUser = oldUser;
		userHome = oldHome;
		applyColor();
		interfaceScreen();
		return;
	}
	bsod("16");
}

int main(int argc, char* argv[]) {
	HANDLE hMutex = CreateMutexA(NULL, TRUE, "Global\\ARSLANIUS_Running_Protected");
	if (GetLastError() == ERROR_ALREADY_EXISTS) {
		int result = MessageBoxW(NULL, L"ARSLANIUS already exists! If you want to create a new copy, click Yes; otherwise, click No.", L"WARNING", MB_ICONWARNING | MB_YESNO);
		if (result == IDNO || result == IDCANCEL) {
			return 0;
		}
	}
	HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
	DWORD dwMode = 0;
	GetConsoleMode(hOut, &dwMode);
	SetConsoleMode(hOut, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
	ios_base::sync_with_stdio(false);

	try {
		string Title = getOSName() + " Beta 3";
		SetConsoleTitleA(Title.c_str());

		SetConsoleWidthOnly(120);
		SetConsoleCP(CP_UTF8);
		SetConsoleOutputCP(CP_UTF8);
		thread(garbage_collector).detach();
		BarOSkrnl("initPath");
		for (int i = 1; i < argc; ++i) {
			string arg = argv[i];

			if (arg == "-earlyconsole") {
				BarOSkrnl("EARLY_LAUNCH_CONSOLE");
			}
		}

		bootMenu();
	}
	catch (...) { bsod(""); }

	return 0;
}