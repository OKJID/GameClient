import Foundation

struct SettingsJsonHelper {
    private static let legacySettingsFileName = "settings.json"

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
    
    static func writeSettings(
        cameraMinHeight: Double,
        cameraMaxHeight: Double,
        cameraMaxHeightLocal: Double,
        limitFramerate: Bool,
        fpsLimit: Int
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

        if let data = try? JSONSerialization.data(withJSONObject: json, options: [.prettyPrinted]),
           let jsonString = String(data: data, encoding: .utf8) {
            try? jsonString.write(to: path, atomically: true, encoding: .utf8)
        }
    }
}
