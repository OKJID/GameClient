import Foundation

struct SettingsJsonHelper {
    private static let legacySettingsFileName = "settings.json"
    private static let antiCheatPluginName = "genonline_eos"

    static var settingsFilePath: URL? {
        GameProfile.current.onlineSettingsFileURL
    }

    private static var legacySettingsFilePath: URL? {
        settingsFilePath?.deletingLastPathComponent().appendingPathComponent(legacySettingsFileName)
    }

    static func readSettings() -> [String: Any]? {
        _readJson(at: settingsFilePath)
    }

    static func readLegacySettings() -> [String: Any]? {
        _readJson(at: legacySettingsFilePath)
    }

    private static func _readJson(at path: URL?) -> [String: Any]? {
        guard let path else {
            return nil
        }

        guard FileManager.default.fileExists(atPath: path.path),
              let data = try? Data(contentsOf: path),
              let json = try? JSONSerialization.jsonObject(with: data, options: []) as? [String: Any] else {
            return nil
        }
        return json
    }

    static func isAntiCheatPluginEnabled(in json: [String: Any]) -> Bool {
        let plugins = json["plugins"] as? [[String: Any]] ?? []
        guard let plugin = plugins.first(where: { _isAntiCheatPlugin($0) }) else {
            return SettingsDefaults.easyAntiCheat
        }
        return plugin["anticheat"] as? Bool == true
    }

    static func hasAntiCheatPluginEntry(in json: [String: Any]) -> Bool {
        let plugins = json["plugins"] as? [[String: Any]] ?? []
        return plugins.contains { _isAntiCheatPlugin($0) }
    }

    private static func _isAntiCheatPlugin(_ plugin: [String: Any]) -> Bool {
        plugin["name"] as? String == antiCheatPluginName
    }

    // A missing plugin follows the default. An entry with anticheat false keeps a player who turned it off.
    private static func _plugins(_ current: Any?, withAntiCheat isEnabled: Bool) -> [[String: Any]] {
        let otherPlugins = (current as? [[String: Any]] ?? []).filter { !_isAntiCheatPlugin($0) }
        return [["name": antiCheatPluginName, "anticheat": isEnabled]] + otherPlugins
    }

    static func writeSettings(
        cameraMinHeight: Double,
        cameraMaxHeight: Double,
        cameraMaxHeightLocal: Double,
        limitFramerate: Bool,
        fpsLimit: Int,
        easyAntiCheat: Bool
    ) {
        guard let path = settingsFilePath else {
            return
        }

        let dir = path.deletingLastPathComponent()

        if !FileManager.default.fileExists(atPath: dir.path) {
            try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true, attributes: nil)
        }
        
        var json = readSettings() ?? [:]
        
        var camera = json["camera"] as? [String: Any] ?? [:]
        camera["min_height"] = cameraMinHeight
        camera["max_height_only_when_lobby_host"] = cameraMaxHeight
        camera["max_height_local"] = cameraMaxHeightLocal
        json["camera"] = camera
        
        var render = json["render"] as? [String: Any] ?? [:]
        render["limit_framerate"] = limitFramerate
        render["fps_limit"] = fpsLimit
        json["render"] = render

        json["plugins"] = _plugins(json["plugins"], withAntiCheat: easyAntiCheat)

        if let data = try? JSONSerialization.data(withJSONObject: json, options: [.prettyPrinted]),
           let jsonString = String(data: data, encoding: .utf8) {
            try? jsonString.write(to: path, atomically: true, encoding: .utf8)
        }
    }
}
