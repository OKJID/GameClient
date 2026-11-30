import Foundation

struct InstallContents {
    struct Game: Identifiable {
        let profile: GameProfile
        let directory: URL

        var id: GameID { profile.id }
    }

    let games: [Game]
    let modsDirectory: URL
    let mods: [GameProfile]

    init(root: URL) {
        let fm = FileManager.default
        games = GameProfile.baseGames.compactMap { profile in
            GameProfile.installDirectory(for: profile.id, under: root).map { Game(profile: profile, directory: $0) }
        }
        modsDirectory = root.appendingPathComponent(ModSpec.modsDirName, isDirectory: true)
        mods = GameProfile.mods.filter { profile in
            guard let directory = profile.modDirectory(installRoot: root) else { return false }
            return fm.fileExists(atPath: directory.path)
        }
    }
}
