import SwiftUI

struct DirectoryTreeView: View {
    let root: URL
    let accent: Color

    var body: some View {
        let entries = FolderEntry.entries(in: root)

        VStack(alignment: .leading, spacing: FolderTreeStyle.spacing) {
            PathLink(url: root, title: root.path, accent: accent)

            if !entries.isEmpty {
                TreeBranch(title: L10n.folders.contents, count: entries.count) {
                    ForEach(entries) { entry in
                        PathLink(url: entry.url, title: entry.name, accent: accent)
                    }
                }
                .padding(.leading, FolderTreeStyle.indent)
            }
        }
    }
}
