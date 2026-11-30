import SwiftUI
import AppKit

struct FoldersPageView: View {
    private enum Confirmation: Identifiable {
        case clear(FolderAnchor, FolderClearScope)
        case removeMod(GameProfile, URL)

        var id: String {
            switch self {
            case .clear(let anchor, let scope): return "clear:\(anchor.rawValue):\(scope.rawValue)"
            case .removeMod(let profile, let root): return "mod:\(profile.id.rawValue):\(root.path)"
            }
        }
    }

    @ObservedObject var viewModel: LauncherViewModel

    @State private var confirmation: Confirmation?

    private let pageInset: CGFloat = 32
    private let contentMaxWidth: CGFloat = 960
    private let problemColor = Color(red: 1.0, green: 0.4, blue: 0.35)

    private var accent: Color { viewModel.selectedProfile.theme.accent }
    private var folders: FolderManager { viewModel.folderManager }
    private var isLocked: Bool { viewModel.hasRunningJobs }

    private var localArchive: URL? {
        viewModel.installPath.isEmpty ? nil : URL(fileURLWithPath: viewModel.installPath, isDirectory: true)
    }

    private var localArchiveAnchor: FolderAnchor? {
        guard let localArchive else { return nil }
        return FolderAnchor.installs(for: .local).first { folders.location(of: $0).isSameLocation(as: localArchive) }
    }

    private var showsSeparateLocalArchive: Bool {
        viewModel.activeTab == .local && localArchiveAnchor == nil
    }

    private func sizeText(of anchor: FolderAnchor) -> String {
        guard let bytes = folders.sizes[anchor] else { return "…" }
        return ByteCountFormatter.string(fromByteCount: bytes, countStyle: .file)
    }

    private func cardTitle(of anchor: FolderAnchor) -> String {
        guard anchor == localArchiveAnchor else { return anchor.title }
        return "\(anchor.title) · \(L10n.folders.localArchive)"
    }

    private func requestModRemoval(_ profile: GameProfile, under root: URL) {
        confirmation = .removeMod(profile, root)
    }

    private func chooseParent(for anchor: FolderAnchor) {
        let panel = NSOpenPanel()
        panel.canChooseFiles = false
        panel.canChooseDirectories = true
        panel.canCreateDirectories = true
        panel.allowsMultipleSelection = false
        panel.message = String(format: L10n.folders.movePanel, anchor.title)

        guard panel.runModal() == .OK, let url = panel.url else { return }
        viewModel.moveFolder(anchor, into: url)
    }

    private func confirm(_ confirmation: Confirmation) {
        switch confirmation {
        case .clear(let anchor, let scope): viewModel.clearFolder(anchor, scope: scope)
        case .removeMod(let profile, let root): viewModel.removeMod(profile, under: root)
        }
    }

    private func texts(for confirmation: Confirmation) -> (title: String, message: String, action: String) {
        switch confirmation {
        case .clear(let anchor, let scope):
            return (
                anchor.clearVerb.confirmationTitle(for: anchor),
                scope.confirmation(for: anchor, at: folders.location(of: anchor)),
                anchor.clearVerb.confirmationAction
            )
        case .removeMod(let profile, _):
            return (String(format: L10n.mod.confirmRemoveTitle, profile.displayName), L10n.mod.confirmRemoveMsg, L10n.mod.remove)
        }
    }

    var body: some View {
        VStack(spacing: 0) {
            _buildHeader()
                .padding(.horizontal, pageInset)
                .padding(.top, 20)
                .padding(.bottom, 16)

            _buildContent()

            _buildActivity()
                .frame(maxWidth: contentMaxWidth, alignment: .leading)
                .padding(.horizontal, pageInset)
                .padding(.vertical, 12)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(Color.black.opacity(0.6))
        .alert(item: $confirmation) { _buildConfirmationAlert($0) }
        .onChange(of: viewModel.modInstaller.isBusy) { isBusy in
            guard !isBusy else { return }
            folders.measureSizes()
        }
    }

    private func _buildHeader() -> some View {
        HStack(spacing: 16) {
            PageBackButton(accent: accent, action: viewModel.closeFolders)
                .disabled(folders.isBusy)

            Image(systemName: "folder.badge.gearshape")
                .foregroundColor(accent)
            Text(L10n.folders.title)
                .font(.system(size: 18, weight: .black, design: .monospaced))
                .foregroundColor(.white)
            GuideHintButton(anchor: GuideAnchor.folders)

            Spacer()
        }
    }

    private func _buildContent() -> some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 22) {
                Text(L10n.folders.intro)
                    .font(.system(size: 12, design: .monospaced))
                    .foregroundColor(.white.opacity(0.6))
                    .fixedSize(horizontal: false, vertical: true)

                _buildInstallSection()

                ForEach(FolderAnchor.Section.shared, id: \.self) { section in
                    _buildSection(section)
                }
            }
            .frame(maxWidth: contentMaxWidth, alignment: .leading)
            .padding(.horizontal, pageInset)
            .padding(.bottom, 24)
        }
    }

    private func _buildInstallSection() -> some View {
        VStack(alignment: .leading, spacing: 10) {
            _buildSectionTitle(.game)
            LauncherTabBar(viewModel: viewModel, accent: accent)

            if showsSeparateLocalArchive {
                _buildLocalArchive()
            }

            ForEach(FolderAnchor.installs(for: viewModel.activeTab)) { anchor in
                _buildAnchor(anchor)
            }
        }
    }

    private func _buildSection(_ section: FolderAnchor.Section) -> some View {
        VStack(alignment: .leading, spacing: 10) {
            _buildSectionTitle(section)

            ForEach(section.anchors) { anchor in
                _buildAnchor(anchor)
            }
        }
    }

    private func _buildSectionTitle(_ section: FolderAnchor.Section) -> some View {
        HStack(spacing: 6) {
            Text(section.title)
                .font(.system(size: 12, weight: .bold, design: .monospaced))
                .foregroundColor(accent)

            if let anchor = section.guideAnchor {
                GuideHintButton(anchor: anchor)
            }
        }
    }

    private func _buildLocalArchive() -> some View {
        _buildCard {
            _buildCardTitle(L10n.folders.localArchive, detail: nil)

            if let localArchive {
                _buildInstallTree(localArchive)
            }

            _buildLocateButton()
                .disabled(isLocked)
        }
    }

    private func _buildLocateButton() -> some View {
        SheetButton(title: L10n.local.locate, isPrimary: false, accent: accent, action: viewModel.chooseFolder)
    }

    private func _buildAnchor(_ anchor: FolderAnchor) -> some View {
        _buildCard {
            _buildCardTitle(cardTitle(of: anchor), detail: sizeText(of: anchor))
            _buildTree(of: anchor)
            _buildAnchorActions(anchor)
        }
    }

    @ViewBuilder
    private func _buildTree(of anchor: FolderAnchor) -> some View {
        switch anchor.section {
        case .game:
            _buildInstallTree(folders.location(of: anchor))
        case .playerData:
            PlayerDataTreeView(roots: folders.contentRoots(of: anchor), accent: accent)
        case .service:
            DirectoryTreeView(root: folders.location(of: anchor), accent: accent)
        }
    }

    private func _buildInstallTree(_ root: URL) -> some View {
        InstallTreeView(root: root, accent: accent, isLocked: isLocked) { profile in
            requestModRemoval(profile, under: root)
        }
    }

    private func _buildCard<Content: View>(@ViewBuilder content: () -> Content) -> some View {
        VStack(alignment: .leading, spacing: 8, content: content)
            .padding(12)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(RoundedRectangle(cornerRadius: 6).fill(Color.black.opacity(0.4)))
            .overlay(RoundedRectangle(cornerRadius: 6).stroke(accent.opacity(0.25), lineWidth: 1))
    }

    private func _buildCardTitle(_ title: String, detail: String?) -> some View {
        HStack {
            Text(title)
                .font(.system(size: 12, weight: .bold, design: .monospaced))
                .foregroundColor(.white)

            Spacer()

            if let detail {
                Text(detail)
                    .font(.system(size: 11, design: .monospaced))
                    .foregroundColor(.white.opacity(0.6))
            }
        }
    }

    private func _buildAnchorActions(_ anchor: FolderAnchor) -> some View {
        HStack(spacing: 10) {
            if anchor == localArchiveAnchor {
                _buildLocateButton()
            }

            if anchor.isMovable {
                SheetButton(title: L10n.folders.move, isPrimary: true, accent: accent) { chooseParent(for: anchor) }
            }

            ForEach(anchor.clearScopes) { scope in
                SheetButton(title: scope.buttonTitle(for: anchor), isPrimary: false, accent: accent) {
                    confirmation = .clear(anchor, scope)
                }
            }
        }
        .disabled(isLocked)
    }

    @ViewBuilder
    private func _buildActivity() -> some View {
        switch folders.activity {
        case .idle:
            EmptyView()
        case .moving(let anchor, let progress):
            _buildMoveProgress(anchor, progress: progress)
        case .clearing(let anchor):
            _buildClearProgress(anchor)
        case .problem(let message):
            Text(message)
                .font(.system(size: 12, design: .monospaced))
                .foregroundColor(problemColor)
                .fixedSize(horizontal: false, vertical: true)
        }
    }

    private func _buildMoveProgress(_ anchor: FolderAnchor, progress: Double) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(String(format: L10n.folders.moving, anchor.title, progress * 100))
                .font(.system(size: 12, weight: .bold, design: .monospaced))
                .foregroundColor(.white.opacity(0.85))

            ProgressView(value: progress)
                .progressViewStyle(.linear)
                .tint(accent)
        }
    }

    private func _buildClearProgress(_ anchor: FolderAnchor) -> some View {
        HStack(spacing: 6) {
            ProgressView()
                .controlSize(.small)
                .frame(width: 13, height: 13)

            Text(anchor.clearVerb.progress(for: anchor))
                .font(.system(size: 12, design: .monospaced))
                .foregroundColor(.white.opacity(0.7))
        }
    }

    private func _buildConfirmationAlert(_ confirmation: Confirmation) -> Alert {
        let text = texts(for: confirmation)
        return Alert(
            title: Text(text.title),
            message: Text(text.message),
            primaryButton: .destructive(Text(text.action)) { confirm(confirmation) },
            secondaryButton: .cancel(Text(L10n.alerts.cancel))
        )
    }
}
