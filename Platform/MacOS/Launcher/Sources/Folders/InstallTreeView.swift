import SwiftUI

struct InstallTreeView: View {
    let root: URL
    let accent: Color
    let isLocked: Bool
    let onRemoveMod: (GameProfile) -> Void

    var body: some View {
        let contents = InstallContents(root: root)

        VStack(alignment: .leading, spacing: FolderTreeStyle.spacing) {
            PathLink(url: root, title: root.path, accent: accent)

            VStack(alignment: .leading, spacing: FolderTreeStyle.spacing) {
                ForEach(contents.games) { game in
                    PathLink(url: game.directory, title: "\(game.directory.lastPathComponent) — \(game.profile.displayName)", accent: accent)
                }

                if !contents.mods.isEmpty {
                    _buildMods(contents)
                }
            }
            .padding(.leading, FolderTreeStyle.indent)
        }
    }

    private func _buildMods(_ contents: InstallContents) -> some View {
        TreeBranch(title: L10n.mod.section, count: contents.mods.count) {
            ForEach(contents.mods) { profile in
                _buildModRow(profile, in: contents.modsDirectory)
            }
        }
    }

    private func _buildModRow(_ profile: GameProfile, in modsDirectory: URL) -> some View {
        HStack {
            PathLink(url: profile.modDirectory(installRoot: root) ?? modsDirectory, title: profile.displayName, accent: accent)

            Spacer()

            SheetButton(title: L10n.mod.remove, isPrimary: false, accent: accent) { onRemoveMod(profile) }
                .disabled(isLocked)
        }
    }
}
