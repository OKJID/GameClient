import SwiftUI

struct AnchorPathRow: View {
    let path: String
    let placeholder: String
    let accent: Color
    let onManage: () -> Void

    private var directory: URL? {
        path.isEmpty ? nil : URL(fileURLWithPath: path, isDirectory: true)
    }

    private var exists: Bool {
        directory?.existsOnDisk ?? false
    }

    private func reveal() {
        directory?.revealInFinder()
    }

    var body: some View {
        HStack(spacing: 12) {
            _buildPathButton()
            _buildManageButton()
        }
        .fixedSize(horizontal: false, vertical: true)
    }

    private func _buildManageButton() -> some View {
        Button(action: onManage) {
            Image(systemName: "folder.badge.gearshape")
                .font(.system(size: 16, weight: .semibold))
                .foregroundColor(.white)
                .padding(.horizontal, 14)
                .frame(maxHeight: .infinity)
                .background(Color.black.opacity(0.85))
                .overlay(RoundedRectangle(cornerRadius: 4).stroke(accent, lineWidth: 1.5))
                .clipShape(RoundedRectangle(cornerRadius: 4))
        }
        .buttonStyle(PlainButtonStyle())
        .hoverTooltip(title: L10n.folders.title, description: L10n.folders.buttonHint, accent: accent, anchor: .trailing)
    }

    private func _buildPathButton() -> some View {
        Button(action: reveal) {
            HStack(spacing: 8) {
                Image(systemName: "folder.fill")
                    .foregroundColor(accent)

                Text(path.isEmpty ? placeholder : path)
                    .font(.system(size: 13, weight: .medium, design: .monospaced))
                    .foregroundColor(.white)
                    .lineLimit(1)
                    .truncationMode(.middle)

                if exists {
                    Image(systemName: "arrow.up.forward.square")
                        .foregroundColor(.white.opacity(0.5))
                }
            }
            .padding(.horizontal, 14)
            .padding(.vertical, 10)
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .leading)
            .background(Color.black.opacity(0.85))
            .overlay(RoundedRectangle(cornerRadius: 4).stroke(accent.opacity(0.5), lineWidth: 1.5))
            .clipShape(RoundedRectangle(cornerRadius: 4))
        }
        .buttonStyle(PlainButtonStyle())
        .disabled(!exists)
        .help(L10n.folders.showInFinder)
    }
}
