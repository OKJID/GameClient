import SwiftUI

struct PlayerDataTreeView: View {
    let roots: [URL]
    let accent: Color

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            ForEach(roots, id: \.self) { root in
                _buildGameFolder(root)
            }
        }
    }

    private func _buildGameFolder(_ root: URL) -> some View {
        VStack(alignment: .leading, spacing: FolderTreeStyle.spacing) {
            PathLink(url: root, title: root.path, accent: accent)

            VStack(alignment: .leading, spacing: FolderTreeStyle.spacing) {
                ForEach(PlayerDataCategory.grouped(FolderEntry.entries(in: root))) { group in
                    _buildGroup(group)
                }
            }
            .padding(.leading, FolderTreeStyle.indent)
        }
    }

    private func _buildGroup(_ group: PlayerDataGroup) -> some View {
        TreeBranch(title: group.category.title, count: group.entries.count) {
            ForEach(group.entries) { entry in
                PathLink(url: entry.url, title: entry.name, accent: accent)
            }
        }
    }
}
