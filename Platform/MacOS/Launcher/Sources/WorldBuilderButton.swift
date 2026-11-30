import SwiftUI
import AppKit

struct WorldBuilderButton: View {
    let accent: Color
    let iconName: String
    let title: String
    let description: String
    let action: () -> Void

    private let size: CGFloat = 57
    private let cornerRadius: CGFloat = 8

    private var iconImage: NSImage? {
        guard let path = Bundle.main.path(forResource: iconName, ofType: "png") else {
            return nil
        }

        return NSImage(contentsOfFile: path)
    }

    var body: some View {
        Button(action: action) {
            face
                .frame(width: size, height: size)
                .shadow(color: accent.opacity(0.5), radius: 12)
        }
        .buttonStyle(PlainButtonStyle())
        .hoverTooltip(title: title, description: description, accent: accent)
    }

    @ViewBuilder
    private var face: some View {
        if let image = iconImage {
            Image(nsImage: image)
                .resizable()
                .aspectRatio(contentMode: .fit)
        } else {
            fallbackFace
        }
    }

    private var fallbackFace: some View {
        Image(systemName: "globe")
            .resizable()
            .aspectRatio(contentMode: .fit)
            .padding(14)
            .foregroundColor(.white)
            .frame(width: size, height: size)
            .background(
                LinearGradient(
                    colors: [accent.opacity(0.3), accent.opacity(0.15)],
                    startPoint: .leading,
                    endPoint: .trailing
                )
            )
            .overlay(RoundedRectangle(cornerRadius: cornerRadius).stroke(accent, lineWidth: 2))
            .clipShape(RoundedRectangle(cornerRadius: cornerRadius))
    }
}
