#pragma once
#include <string>
#include <vector>
#include "GameNetwork/GenOnline/json.hpp"

// The file rules of settings.client.json, shared with the launcher. The client reads the file, never creates it, writes it only when it holds a
// schema_version this client knows and the content changed, and keeps keys it does not know.
namespace GenOnlineClientFile
{
	constexpr int SchemaVersion = 1;
	constexpr const char* SchemaVersionKey = "schema_version";
	constexpr const char* SendCrashReportsKey = "send_crash_reports";

	enum class ReadStatus
	{
		Ok,			// usable and written by this schema version or an older one, the client may save it
		Missing,	// no file, the client uses its built-in defaults and saves nothing
		Unusable,	// the client uses its built-in defaults and leaves the file byte-identical
		Newer,		// a newer schema_version, the client reads it but never writes it
	};

	enum class ValueType
	{
		Object,
		Boolean,
		Number,
		String,
		Array,
	};

	// A key the client reads, as a dotted path from the top level, and the JSON type it must have when present.
	struct KnownKey
	{
		const char* path;
		ValueType type;
	};

	struct ReadResult
	{
		ReadStatus status = ReadStatus::Missing;
		nlohmann::json document = nlohmann::json::object();
		std::string reason;
		int schemaVersion = 0;
	};

	ReadResult Classify(bool bFound, bool bReadable, const std::string& bytes, const std::vector<KnownKey>& knownKeys);

	// Returns TRUE when the file may be written and the document to write differs from the one read from it.
	bool ShouldSave(ReadStatus status, const nlohmann::json& onDisk, const nlohmann::json& toWrite);

	// %LOCALAPPDATA%\genonline without a trailing separator, empty when the folder cannot be resolved.
	std::wstring RootFolder();

	// Replaces RootFolder() for this process, so the unit tests never write into the profile of the player. Empty restores the default.
	void SetRootFolderOverride(const std::wstring& folder);

	// RootFolder()\settings.client.json, empty when the folder cannot be resolved.
	std::wstring DefaultPath();

	// RootFolder()\crashes\ in the code page of the char file APIs, empty when the folder cannot be resolved or represented.
	std::string CrashDumpParentFolder();

	// RootFolder()\<game>\leaf in the code page of the char file APIs, empty when the folder cannot be resolved or represented.
	// Each game has its own folder because both games write files with the same names and game specific content.
	std::string GameFile(const char* leaf);

	// Objects merge key by key with the overlay winning, any other value, an array included, replaces the base value.
	nlohmann::json MergeOverlay(const nlohmann::json& base, const nlohmann::json& overlay);
	// Removes from settings every key the overlay sets, so a save never writes an overlay value into the file.
	void RemoveOverlayKeys(nlohmann::json& settings, const nlohmann::json& overlay);
	// Puts the value the file holds back on every key the overlay sets, or removes the key the file never had, after a save rebuilt its sections.
	void RestoreOverlayKeys(nlohmann::json& updated, const nlohmann::json& file, const nlohmann::json& overlay);

	// Reads one -settings value, inline JSON when it starts with an opening brace and a file path otherwise.
	// Returns FALSE with a reason and leaves overlay untouched when the value is not a JSON object.
	bool ParseOverlay(const std::string& value, nlohmann::json& overlay, std::string& reason);

	ReadResult Read(const std::wstring& path, const std::vector<KnownKey>& knownKeys);

	// Replaces an existing file through a temporary file in the same folder. Returns FALSE and writes nothing when the file does not exist.
	bool WriteExisting(const std::wstring& path, const std::string& bytes);

	// Returns TRUE when crash reports may be sent. A missing file, an unusable file and a missing key keep crash reports on.
	// A send_crash_reports value other than true turns them off.
	bool SendCrashReports(const ReadResult& file);

	// Reads the file at path for SendCrashReports only, so a wrong type of another key does not matter. Never creates the file.
	bool ReadSendCrashReports(const std::wstring& path);

	// The services this build talks to, "live" or "test". A release candidate tag, vYYYY.M.PATCH-rc.N and nothing after it,
	// gives "test". Every other tag, a development build past a tag and a build without a tag give "live".
	std::string EnvironmentOfTag(const std::string& tag);

	// The network.environment of settings.client.json: "live" or "test". Empty when the file cannot be used, the key is missing, has another
	// type or holds another value. The client never writes this key, it only keeps it.
	std::string EnvironmentOverride(const ReadResult& file);

	// The data.game_folders entry of the game, "zerohour" or "generals", in UTF-8. Empty when the section or the key is missing or not a string.
	// The launcher writes these folders, the client only reads them.
	std::string GameFolder(const nlohmann::json& document, const char* game);

	// Reads the file at path for EnvironmentOverride only, so a wrong type of another key does not matter. Never creates the file.
	std::string ReadEnvironmentOverride(const std::wstring& path);

	// The override wins over the tag.
	std::string ChooseEnvironment(const std::string& tag, const std::string& overrideValue);

	// Creates the file and its folder with the given content. Returns FALSE and changes nothing when the file already exists.
	bool CreateNew(const std::wstring& path, const std::string& bytes);
}
