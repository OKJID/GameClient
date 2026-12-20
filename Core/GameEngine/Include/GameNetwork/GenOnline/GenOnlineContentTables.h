#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Hashes of the loaded data tables that the service asks for with content probes.
namespace GenOnlineContentTables
{
	// One row per definition, its name and a CRC of its fields.
	typedef std::vector<std::pair<std::string, uint32_t> > Rows;

	// The rows are sorted by name first, so the value does not depend on the order of the store.
	uint32_t HashRows(Rows rows);

	extern const char* const TABLE_NAMES[2];

	// Returns false for a table this client does not know or that is not loaded.
	bool HashTable(const std::string& table, uint32_t& hash);

	// The rows of a loaded table, false for a table this client does not know or that is not loaded.
	bool CollectTable(const std::string& table, Rows& rows);

	// The sorted rows at the positions part, part + parts, part + 2 * parts and so on, as length, name and field CRC.
	std::string CanonicalBytes(Rows rows, int part, int parts);

	// Lowercase hex SHA-256 of the nonce followed by the canonical bytes, empty when the hash fails.
	std::string ProbeDigest(const std::string& nonce, const std::string& canonicalBytes);

	// The answer to a content probe, false when the nonce is not base64, the slice is out of range or the table is not loaded.
	bool ContentProbeHash(const std::string& nonceBase64, const std::string& table, int part, int parts, std::string& hash);
}
