import SwiftUI
import AppKit

struct PathLink: View {
    let url: URL
    let title: String
    let accent: Color

    private var exists: Bool { url.existsOnDisk }
    private var isDirectory: Bool { url.isExistingDirectory }

    var body: some View {
        Button(action: url.revealInFinder) {
            HStack(spacing: 6) {
                Image(systemName: isDirectory || !exists ? "folder.fill" : "doc")
                    .foregroundColor(exists ? accent : .white.opacity(0.35))

                Text(title)
                    .underline(exists)
                    .foregroundColor(exists ? accent : .white.opacity(0.45))
                    .lineLimit(1)
                    .truncationMode(.middle)

                if !exists {
                    Text(L10n.folders.notCreated)
                        .foregroundColor(.white.opacity(0.45))
                }
            }
            .font(.system(size: 11, design: .monospaced))
        }
        .buttonStyle(PlainButtonStyle())
        .disabled(!exists)
        .help(L10n.folders.showInFinder)
        .onHover { inside in
            guard exists else { return }
            if inside { NSCursor.pointingHand.push() } else { NSCursor.pop() }
        }
    }
}
