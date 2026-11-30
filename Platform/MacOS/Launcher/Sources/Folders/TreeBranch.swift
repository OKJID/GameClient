import SwiftUI

struct TreeBranch<Content: View>: View {
    let title: String
    let count: Int
    let content: () -> Content

    @State private var isExpanded: Bool

    init(title: String, count: Int, @ViewBuilder content: @escaping () -> Content) {
        self.title = title
        self.count = count
        self.content = content
        _isExpanded = State(initialValue: count <= FolderTreeStyle.expandedEntryLimit)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: FolderTreeStyle.spacing) {
            _buildHeader()

            if isExpanded {
                VStack(alignment: .leading, spacing: FolderTreeStyle.spacing, content: content)
                    .padding(.leading, FolderTreeStyle.indent)
            }
        }
    }

    private func _buildHeader() -> some View {
        Button(action: { isExpanded.toggle() }) {
            HStack(spacing: 6) {
                Image(systemName: isExpanded ? "chevron.down" : "chevron.right")
                    .font(.system(size: 9, weight: .bold))
                    .frame(width: 10)

                Text("\(title) (\(count))")
                    .font(.system(size: 11, weight: .bold, design: .monospaced))
            }
            .foregroundColor(.white.opacity(0.75))
            .contentShape(Rectangle())
        }
        .buttonStyle(PlainButtonStyle())
    }
}
