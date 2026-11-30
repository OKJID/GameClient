import SwiftUI

struct PanelButton: View {
    let title: String
    let accent: Color
    var expands = false
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            Text(title)
                .font(.system(size: 13, weight: .bold, design: .monospaced))
                .foregroundColor(.white)
                .padding(.horizontal, 18)
                .padding(.vertical, 10)
                .frame(maxWidth: expands ? .infinity : nil)
                .background(Color.black.opacity(0.85))
                .overlay(RoundedRectangle(cornerRadius: 4).stroke(accent, lineWidth: 1.5))
                .clipShape(RoundedRectangle(cornerRadius: 4))
        }
        .buttonStyle(PlainButtonStyle())
    }
}
