import SwiftUI
import AppKit

struct DiscInstallSheet: View {
    @ObservedObject var selection: DiscSelection
    let accent: Color
    let onInstall: () -> Void

    @Environment(\.dismiss) private var dismiss

    private let sheetWidth: CGFloat = 560
    private let panelBackground = Color(red: 0.07, green: 0.07, blue: 0.08)
    private let readyColor = Color(red: 0.1, green: 0.9, blue: 0.4)
    private let errorColor = Color(red: 1.0, green: 0.4, blue: 0.35)

    private var missingText: String {
        String(format: L10n.disc.missing, selection.missingSlots.map(\.title).joined(separator: ", "))
    }

    private func chooseDisc(for slot: DiscSlot) {
        let panel = NSOpenPanel()
        panel.canChooseFiles = true
        panel.canChooseDirectories = true
        panel.allowsMultipleSelection = false
        panel.message = String(format: L10n.disc.choosePanel, slot.title)

        guard panel.runModal() == .OK, let url = panel.url else { return }
        selection.choose(url, for: slot)
    }

    private func chooseAllDiscs() {
        let panel = NSOpenPanel()
        panel.canChooseFiles = true
        panel.canChooseDirectories = true
        panel.allowsMultipleSelection = true
        panel.message = L10n.local.discPanelMessage

        guard panel.runModal() == .OK, !panel.urls.isEmpty else { return }
        selection.chooseAll(panel.urls)
    }

    private func install() {
        guard selection.isComplete else { return }

        dismiss()
        onInstall()
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            _buildHeader()
            _buildChooseAll()

            ForEach(DiscSlot.allCases) { slot in
                _buildSlot(slot)
            }

            if !selection.isComplete {
                _buildMissing()
            }

            _buildActions()
        }
        .padding(24)
        .frame(width: sheetWidth)
        .background(panelBackground)
    }

    private func _buildHeader() -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(L10n.disc.title)
                .font(.system(size: 14, weight: .black, design: .monospaced))
                .foregroundColor(.white)

            PathText.make(L10n.disc.intro, path: DiscInstaller.destinationRoot.path, textColor: .white.opacity(0.6), pathColor: accent)
                .font(.system(size: 11, design: .monospaced))
                .fixedSize(horizontal: false, vertical: true)
        }
    }

    private func _buildChooseAll() -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(L10n.disc.allHint)
                .font(.system(size: 10, design: .monospaced))
                .foregroundColor(.white.opacity(0.6))
                .fixedSize(horizontal: false, vertical: true)

            HStack(spacing: 10) {
                _buildButton(title: L10n.disc.allButton, isPrimary: true, action: chooseAllDiscs)
                    .disabled(selection.isScanning)

                if selection.isScanning {
                    _buildProgress(L10n.disc.scanning)
                }
            }
        }
    }

    private func _buildSlot(_ slot: DiscSlot) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(slot.title)
                .font(.system(size: 11, weight: .bold, design: .monospaced))
                .foregroundColor(.white)

            Text(slot.hint)
                .font(.system(size: 10, design: .monospaced))
                .foregroundColor(.white.opacity(0.6))
                .fixedSize(horizontal: false, vertical: true)

            HStack(spacing: 10) {
                _buildButton(title: L10n.local.locate, isPrimary: false) { chooseDisc(for: slot) }
                    .disabled(selection.isScanning)

                _buildSlotStatus(selection.state(of: slot))
            }
        }
        .padding(10)
        .background(Color.black.opacity(0.35))
        .overlay(RoundedRectangle(cornerRadius: 4).stroke(accent.opacity(0.25), lineWidth: 1))
        .clipShape(RoundedRectangle(cornerRadius: 4))
    }

    @ViewBuilder
    private func _buildSlotStatus(_ state: DiscSlotState) -> some View {
        switch state {
        case .empty:
            EmptyView()
        case .checking:
            _buildProgress(L10n.disc.checking)
        case .ready(let identity):
            _buildStatus(icon: "checkmark.circle.fill", color: readyColor, text: identity.source.lastPathComponent)
        case .rejected(let source, let reason):
            _buildStatus(icon: "xmark.octagon.fill", color: errorColor, text: "\(source.lastPathComponent) — \(reason)")
        }
    }

    private func _buildStatus(icon: String, color: Color, text: String) -> some View {
        HStack(alignment: .top, spacing: 6) {
            Image(systemName: icon)
                .font(.system(size: 12))
                .foregroundColor(color)

            Text(text)
                .font(.system(size: 10, design: .monospaced))
                .foregroundColor(color)
                .fixedSize(horizontal: false, vertical: true)
        }
    }

    private func _buildProgress(_ text: String) -> some View {
        HStack(spacing: 6) {
            ProgressView()
                .controlSize(.small)
                .frame(width: 13, height: 13)

            Text(text)
                .font(.system(size: 10, design: .monospaced))
                .foregroundColor(.white.opacity(0.7))
        }
    }

    private func _buildMissing() -> some View {
        Text(missingText)
            .font(.system(size: 11, design: .monospaced))
            .foregroundColor(.orange)
            .fixedSize(horizontal: false, vertical: true)
    }

    private func _buildActions() -> some View {
        HStack(spacing: 10) {
            Spacer()

            _buildButton(title: L10n.alerts.cancel, isPrimary: false, action: { dismiss() })
                .keyboardShortcut(.cancelAction)

            if selection.isComplete {
                _buildButton(title: L10n.disc.install, isPrimary: true, action: install)
                    .keyboardShortcut(.defaultAction)
            }
        }
    }

    private func _buildButton(title: String, isPrimary: Bool, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(title)
                .textCase(.uppercase)
                .font(.system(size: 12, weight: .bold, design: .monospaced))
                .foregroundColor(.white.opacity(0.85))
                .padding(.horizontal, 16)
                .padding(.vertical, 8)
                .background(isPrimary ? accent.opacity(0.25) : Color.white.opacity(0.05))
                .overlay(RoundedRectangle(cornerRadius: 4).stroke(isPrimary ? accent : Color.white.opacity(0.15), lineWidth: 1))
                .clipShape(RoundedRectangle(cornerRadius: 4))
        }
        .buttonStyle(PlainButtonStyle())
    }
}
