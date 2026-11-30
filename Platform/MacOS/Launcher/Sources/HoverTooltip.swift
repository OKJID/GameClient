import SwiftUI
import AppKit

struct HoverTooltip: ViewModifier {
    let title: String
    let description: String
    let accent: Color
    let anchor: HorizontalAlignment

    private let width: CGFloat = 280
    private let gap: CGFloat = 2

    @State private var isHovering = false

    func body(content: Content) -> some View {
        content
            .onHover { inside in
                isHovering = inside
                if inside { NSCursor.pointingHand.push() } else { NSCursor.pop() }
            }
            .overlay(alignment: Alignment(horizontal: anchor, vertical: .top)) {
                if isHovering {
                    _buildTooltip()
                        .alignmentGuide(.top) { $0[.bottom] + gap }
                        .allowsHitTesting(false)
                }
            }
    }

    private func _buildTooltip() -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(title)
                .font(.system(size: 13, weight: .bold, design: .monospaced))
                .foregroundColor(accent)
            Text(description)
                .font(.system(size: 12, design: .monospaced))
                .foregroundColor(.white.opacity(0.85))
                .fixedSize(horizontal: false, vertical: true)
        }
        .padding(10)
        .frame(width: width, alignment: .leading)
        .background(RoundedRectangle(cornerRadius: 6).fill(Color.black.opacity(0.85)))
        .overlay(RoundedRectangle(cornerRadius: 6).stroke(accent.opacity(0.6), lineWidth: 1))
    }
}

extension View {
    func hoverTooltip(title: String, description: String, accent: Color, anchor: HorizontalAlignment = .center) -> some View {
        modifier(HoverTooltip(title: title, description: description, accent: accent, anchor: anchor))
    }
}
