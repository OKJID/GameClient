#include "GameNetwork/GenOnline/GenOnlineClientFile.h"
#if defined(_WIN32)
#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>
#elif defined(__APPLE__)
#include <windows.h>
#else
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#endif
#include <filesystem>
#include <fstream>
#include <iterator>

namespace GenOnlineClientFile
{
// A file larger than this is not a settings file.
static const LONGLONG kMaxFileBytes = 16 * 1024 * 1024;

static bool HasType(const nlohmann::json& value, ValueType type)
{
	switch (type)
	{
	case ValueType::Object:
		return value.is_object();
	case ValueType::Boolean:
		return value.is_boolean();
	case ValueType::Number:
		return value.is_number();
	case ValueType::String:
		return value.is_string();
	case ValueType::Array:
		return value.is_array();
	}
	return false;
}

static const char* TypeName(ValueType type)
{
	switch (type)
	{
	case ValueType::Object:
		return "an object";
	case ValueType::Boolean:
		return "a boolean";
	case ValueType::Number:
		return "a number";
	case ValueType::String:
		return "a string";
	case ValueType::Array:
		return "a list";
	}
	return "known";
}

// Finds the value at a dotted path. Returns nullptr when a part is missing or a parent is not an object, the parent has its own entry.
static const nlohmann::json* Find(const nlohmann::json& document, const std::string& path)
{
	const nlohmann::json* node = &document;
	size_t start = 0;
	for (;;)
	{
		const size_t dot = path.find('.', start);
		const std::string part = path.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
		if (!node->is_object())
		{
			return nullptr;
		}
		const auto found = node->find(part);
		if (found == node->end())
		{
			return nullptr;
		}
		node = &*found;
		if (dot == std::string::npos)
		{
			return node;
		}
		start = dot + 1;
	}
}

static ReadResult Unusable(const std::string& reason)
{
	ReadResult result;
	result.status = ReadStatus::Unusable;
	result.reason = reason;
	return result;
}

ReadResult Classify(bool bFound, bool bReadable, const std::string& bytes, const std::vector<KnownKey>& knownKeys)
{
	if (!bFound)
	{
		return ReadResult();
	}

	if (!bReadable)
	{
		return Unusable("the file cannot be read or is too large");
	}

	nlohmann::json document = nlohmann::json::parse(bytes, nullptr, false);
	if (document.is_discarded())
	{
		return Unusable("the file is not valid JSON");
	}

	if (!document.is_object())
	{
		return Unusable("the top level is not an object");
	}

	// A file without schema_version counts as the current version and gets one on the next save.
	int schemaVersion = SchemaVersion;
	const auto version = document.find(SchemaVersionKey);
	if (version != document.end())
	{
		if (!version->is_number_integer())
		{
			return Unusable(std::string(SchemaVersionKey) + " is not a whole number");
		}
		const long long value = version->get<long long>();
		if (value < 1)
		{
			return Unusable(std::string(SchemaVersionKey) + " " + std::to_string(value) + " is not a known version");
		}
		schemaVersion = value > 0x7fffffff ? 0x7fffffff : static_cast<int>(value);
	}

	for (const KnownKey& key : knownKeys)
	{
		const nlohmann::json* value = Find(document, key.path);
		if (value != nullptr && !HasType(*value, key.type))
		{
			return Unusable(std::string(key.path) + " is not " + TypeName(key.type));
		}
	}

	ReadResult result;
	result.status = schemaVersion > SchemaVersion ? ReadStatus::Newer : ReadStatus::Ok;
	result.document = std::move(document);
	result.schemaVersion = schemaVersion;
	return result;
}

bool ShouldSave(ReadStatus status, const nlohmann::json& onDisk, const nlohmann::json& toWrite)
{
	return status == ReadStatus::Ok && onDisk != toWrite;
}

// A function local, so a static object of another file can set it before main.
static std::wstring& RootFolderOverride()
{
	static std::wstring folder;
	return folder;
}

void SetRootFolderOverride(const std::wstring& folder)
{
	RootFolderOverride() = folder;
}

std::wstring RootFolder()
{
	if (!RootFolderOverride().empty())
	{
		return RootFolderOverride();
	}
#ifdef __APPLE__
	return std::wstring();
#elif !defined(_WIN32)
	// The per user application data folder of macOS and of the XDG layout on Linux.
	std::filesystem::path folder;
#if defined(__APPLE__)
	const char* home = getenv("HOME");
	if (home != nullptr && home[0] != '\0')
		folder = std::filesystem::path(home) / "Library" / "Application Support";
#else
	const char* dataHome = getenv("XDG_DATA_HOME");
	const char* home = getenv("HOME");
	if (dataHome != nullptr && dataHome[0] != '\0')
		folder = dataHome;
	else if (home != nullptr && home[0] != '\0')
		folder = std::filesystem::path(home) / ".local" / "share";
#endif
	return folder.empty() ? std::wstring() : (folder / "genonline").wstring();
#else
	PWSTR folder = nullptr;
	std::wstring path;
	if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &folder)) && folder != nullptr && folder[0] != L'\0')
	{
		path = std::wstring(folder) + L"\\genonline";
	}
	CoTaskMemFree(folder);
	return path;
#endif
}

#if defined(_WIN32) || defined(__APPLE__)
static std::string NarrowPath(const std::wstring& wide)
{
	BOOL usedDefaultChar = FALSE;
	const int size = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, wide.c_str(), -1, nullptr, 0, nullptr, &usedDefaultChar);
	if (size <= 0 || usedDefaultChar)
		return std::string();
	std::string path(size, '\0');
	WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, wide.c_str(), -1, &path[0], size, nullptr, &usedDefaultChar);
	path.resize(size - 1);
	return usedDefaultChar ? std::string() : path;
}
#endif

std::string CrashDumpParentFolder()
{
	const std::wstring root = RootFolder();
	if (root.empty())
		return std::string();
#if !defined(_WIN32) && !defined(__APPLE__)
	std::error_code error;
	const std::filesystem::path crashes = std::filesystem::path(root) / "crashes";
	std::filesystem::create_directories(crashes, error);
	return error ? std::string() : crashes.string() + "/";
#else
	const std::wstring folder = root + L"\\crashes\\";
	CreateDirectoryW(root.c_str(), nullptr);
	CreateDirectoryW(folder.c_str(), nullptr);
	return NarrowPath(folder);
#endif
}

std::string GameFile(const char* leaf)
{
	const std::wstring root = RootFolder();
	if (root.empty())
		return std::string();
#if defined(RTS_ZEROHOUR)
	const wchar_t* gameFolder = L"zerohour";
#else
	const wchar_t* gameFolder = L"generals";
#endif
#if !defined(_WIN32) && !defined(__APPLE__)
	std::error_code error;
	const std::filesystem::path folder = std::filesystem::path(root) / gameFolder;
	std::filesystem::create_directories(folder, error);
	return error ? std::string() : (folder / leaf).string();
#else
	const std::wstring folder = root + L"\\" + gameFolder;
	CreateDirectoryW(root.c_str(), nullptr);
	CreateDirectoryW(folder.c_str(), nullptr);
	const std::string narrow = NarrowPath(folder);
	return narrow.empty() ? narrow : narrow + "\\" + leaf;
#endif
}

std::wstring DefaultPath()
{
	const std::wstring root = RootFolder();
#if !defined(_WIN32) && !defined(__APPLE__)
	return root.empty() ? root : (std::filesystem::path(root) / "settings.client.json").wstring();
#else
	return root.empty() ? root : root + L"\\settings.client.json";
#endif
}

nlohmann::json MergeOverlay(const nlohmann::json& base, const nlohmann::json& overlay)
{
	if (!base.is_object() || !overlay.is_object())
		return overlay;

	nlohmann::json merged = base;
	for (auto it = overlay.begin(); it != overlay.end(); ++it)
	{
		const auto found = base.find(it.key());
		merged[it.key()] = found == base.end() ? it.value() : MergeOverlay(*found, it.value());
	}
	return merged;
}

void RemoveOverlayKeys(nlohmann::json& settings, const nlohmann::json& overlay)
{
	if (!settings.is_object() || !overlay.is_object())
		return;

	for (auto it = overlay.begin(); it != overlay.end(); ++it)
	{
		const auto found = settings.find(it.key());
		if (found == settings.end())
			continue;
		if (it.value().is_object() && found->is_object())
			RemoveOverlayKeys(*found, it.value());
		else
			settings.erase(found);
	}
}

void RestoreOverlayKeys(nlohmann::json& updated, const nlohmann::json& file, const nlohmann::json& overlay)
{
	if (!updated.is_object() || !overlay.is_object())
		return;

	for (auto it = overlay.begin(); it != overlay.end(); ++it)
	{
		const bool bFileHas = file.is_object() && file.contains(it.key());
		const auto found = updated.find(it.key());
		if (it.value().is_object() && found != updated.end() && found->is_object() && (!bFileHas || file[it.key()].is_object()))
			RestoreOverlayKeys(*found, bFileHas ? file[it.key()] : nlohmann::json::object(), it.value());
		else if (bFileHas)
			updated[it.key()] = file[it.key()];
		else if (found != updated.end())
			updated.erase(found);
	}
}

bool ParseOverlay(const std::string& value, nlohmann::json& overlay, std::string& reason)
{
	std::string text;
	const size_t first = value.find_first_not_of(" \t\r\n");
	if (first != std::string::npos && value[first] == '{')
	{
		text = value;
	}
	else
	{
		std::error_code ec;
		const std::uintmax_t size = std::filesystem::file_size(value, ec);
		if (ec || size > static_cast<std::uintmax_t>(kMaxFileBytes))
		{
			reason = "the file cannot be read";
			return false;
		}
		std::ifstream file(value, std::ios::binary);
		if (!file)
		{
			reason = "the file cannot be opened";
			return false;
		}
		text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
	}

	nlohmann::json parsed = nlohmann::json::parse(text, nullptr, false);
	if (parsed.is_discarded() || !parsed.is_object())
	{
		reason = "it is not a JSON object";
		return false;
	}
	overlay = std::move(parsed);
	return true;
}

ReadResult Read(const std::wstring& path, const std::vector<KnownKey>& knownKeys)
{
#if !defined(_WIN32) && !defined(__APPLE__)
	std::error_code error;
	const std::filesystem::path filePath(path);
	if (!std::filesystem::exists(filePath, error))
	{
		return Classify(false, false, std::string(), knownKeys);
	}
	std::string bytes;
	bool bReadable = false;
	const std::uintmax_t size = std::filesystem::file_size(filePath, error);
	if (!error && size <= (std::uintmax_t)kMaxFileBytes)
	{
		std::ifstream stream(filePath, std::ios::binary);
		bytes.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
		bReadable = stream.good() || stream.eof();
	}
	return Classify(true, bReadable, bytes, knownKeys);
#else
	HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
	{
		const DWORD error = GetLastError();
		const bool bFound = error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND;
		return Classify(bFound, false, std::string(), knownKeys);
	}

	std::string bytes;
	bool bReadable = false;
	LARGE_INTEGER size = {};
	if (GetFileSizeEx(file, &size) && size.QuadPart >= 0 && size.QuadPart <= kMaxFileBytes)
	{
		bytes.resize(static_cast<size_t>(size.QuadPart));
		DWORD total = 0;
		bReadable = true;
		while (total < bytes.size())
		{
			DWORD read = 0;
			if (!ReadFile(file, &bytes[total], static_cast<DWORD>(bytes.size()) - total, &read, nullptr) || read == 0)
			{
				bReadable = false;
				break;
			}
			total += read;
		}
	}
	CloseHandle(file);
	return Classify(true, bReadable, bytes, knownKeys);
#endif
}

bool SendCrashReports(const ReadResult& file)
{
	if (file.status != ReadStatus::Ok && file.status != ReadStatus::Newer)
	{
		return true;
	}
	const auto value = file.document.find(SendCrashReportsKey);
	if (value == file.document.end())
	{
		return true;
	}
	return value->is_boolean() && value->get<bool>();
}

bool ReadSendCrashReports(const std::wstring& path)
{
	if (path.empty())
	{
		return true;
	}
	return SendCrashReports(Read(path, {}));
}

static bool SkipDigits(const std::string& text, size_t& pos, size_t minDigits, size_t maxDigits)
{
	size_t count = 0;
	while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9')
	{
		++pos;
		++count;
	}
	return count >= minDigits && count <= maxDigits;
}

static bool SkipText(const std::string& text, size_t& pos, const char* expected)
{
	const std::string wanted(expected);
	if (text.compare(pos, wanted.size(), wanted) != 0)
	{
		return false;
	}
	pos += wanted.size();
	return true;
}

std::string EnvironmentOfTag(const std::string& tag)
{
	size_t pos = 0;
	const bool bCandidate = SkipText(tag, pos, "v") && SkipDigits(tag, pos, 4, 4) && SkipText(tag, pos, ".") && SkipDigits(tag, pos, 1, 2)
		&& SkipText(tag, pos, ".") && SkipDigits(tag, pos, 1, 9) && SkipText(tag, pos, "-rc.") && SkipDigits(tag, pos, 1, 9) && pos == tag.size();
	return bCandidate ? "test" : "live";
}

std::string EnvironmentOverride(const ReadResult& file)
{
	if (file.status != ReadStatus::Ok && file.status != ReadStatus::Newer)
	{
		return std::string();
	}
	const auto network = file.document.find("network");
	if (network == file.document.end() || !network->is_object())
	{
		return std::string();
	}
	const auto value = network->find("environment");
	if (value == network->end() || !value->is_string())
	{
		return std::string();
	}
	const std::string environment = value->get<std::string>();
	return environment == "live" || environment == "test" ? environment : std::string();
}

std::string GameFolder(const nlohmann::json& document, const char* game)
{
	if (!document.is_object() || game == nullptr)
	{
		return std::string();
	}
	const auto data = document.find("data");
	if (data == document.end() || !data->is_object())
	{
		return std::string();
	}
	const auto folders = data->find("game_folders");
	if (folders == data->end() || !folders->is_object())
	{
		return std::string();
	}
	const auto value = folders->find(game);
	return value != folders->end() && value->is_string() ? value->get<std::string>() : std::string();
}

std::string ReadEnvironmentOverride(const std::wstring& path)
{
	if (path.empty())
	{
		return std::string();
	}
	return EnvironmentOverride(Read(path, {}));
}

std::string ChooseEnvironment(const std::string& tag, const std::string& overrideValue)
{
	return overrideValue.empty() ? EnvironmentOfTag(tag) : overrideValue;
}

#if !defined(_WIN32) && !defined(__APPLE__)
static bool WriteAndSync(FILE* file, const std::string& bytes)
{
	bool bWritten = bytes.empty() || fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
	bWritten = bWritten && fflush(file) == 0 && fsync(fileno(file)) == 0;
	return fclose(file) == 0 && bWritten;
}

bool CreateNew(const std::wstring& path, const std::string& bytes)
{
	if (path.empty())
	{
		return false;
	}
	const std::filesystem::path filePath(path);
	std::error_code error;
	std::filesystem::create_directories(filePath.parent_path(), error);
	// The x mode fails on an existing file, so a file that appears in the meantime is never replaced.
	FILE* file = fopen(filePath.c_str(), "wbx");
	if (file == nullptr)
	{
		return false;
	}
	const bool bWritten = WriteAndSync(file, bytes);
	if (!bWritten)
	{
		std::filesystem::remove(filePath, error);
	}
	return bWritten;
}

bool WriteExisting(const std::wstring& path, const std::string& bytes)
{
	std::error_code error;
	const std::filesystem::path filePath(path);
	if (path.empty() || !std::filesystem::exists(filePath, error))
	{
		return false;
	}
	std::filesystem::path tempPath = filePath;
	tempPath += "." + std::to_string(getpid()) + ".tmp";
	FILE* file = fopen(tempPath.c_str(), "wb");
	if (file == nullptr)
	{
		return false;
	}
	bool bWritten = WriteAndSync(file, bytes);
	if (bWritten)
	{
		std::filesystem::rename(tempPath, filePath, error);
		bWritten = !error;
	}
	if (!bWritten)
	{
		std::filesystem::remove(tempPath, error);
	}
	return bWritten;
}
#else
bool CreateNew(const std::wstring& path, const std::string& bytes)
{
	const size_t slash = path.find_last_of(L"\\/");
	if (path.empty() || slash == std::wstring::npos)
	{
		return false;
	}
	const std::wstring folder = path.substr(0, slash);
	if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
	{
		return false;
	}

	// CREATE_NEW fails on an existing file, so a file that appears in the meantime is never replaced.
	HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
	{
		return false;
	}
	bool bWritten = true;
	size_t total = 0;
	while (total < bytes.size())
	{
		DWORD written = 0;
		if (!WriteFile(file, bytes.data() + total, static_cast<DWORD>(bytes.size() - total), &written, nullptr) || written == 0)
		{
			bWritten = false;
			break;
		}
		total += written;
	}
	if (bWritten && !FlushFileBuffers(file))
	{
		bWritten = false;
	}
	if (!CloseHandle(file))
	{
		bWritten = false;
	}
	if (!bWritten)
	{
		DeleteFileW(path.c_str());
	}
	return bWritten;
}

bool WriteExisting(const std::wstring& path, const std::string& bytes)
{
	if (path.empty() || GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
	{
		return false;
	}

	// The process id keeps two clients that save at once from sharing a temporary file.
	const std::wstring tempPath = path + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
	HANDLE file = CreateFileW(tempPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	bool bWritten = true;
	size_t total = 0;
	while (total < bytes.size())
	{
		DWORD written = 0;
		if (!WriteFile(file, bytes.data() + total, static_cast<DWORD>(bytes.size() - total), &written, nullptr) || written == 0)
		{
			bWritten = false;
			break;
		}
		total += written;
	}
	if (bWritten && !FlushFileBuffers(file))
	{
		bWritten = false;
	}
	if (!CloseHandle(file))
	{
		bWritten = false;
	}

	if (bWritten)
	{
		bWritten = MoveFileExW(tempPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
	}

	if (!bWritten)
	{
		DeleteFileW(tempPath.c_str());
	}
	return bWritten;
}
#endif
}
