import Foundation

struct EasyAntiCheatPreference {
    private static let enabledKey = "EasyAntiCheatEnabled"

    static var isEnabled: Bool {
        get {
            UserDefaults.standard.object(forKey: enabledKey) as? Bool ?? SettingsDefaults.easyAntiCheat
        }
        set {
            UserDefaults.standard.set(newValue, forKey: enabledKey)
        }
    }
}
