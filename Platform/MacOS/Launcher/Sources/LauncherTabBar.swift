import SwiftUI

struct LauncherTabBar: View {
    @ObservedObject var viewModel: LauncherViewModel
    let accent: Color

    private func select(_ tab: LauncherViewModel.Tab) {
        if viewModel.activeTab != tab {
            Analytics.logTabSelected(tab.rawValue)
        }

        withAnimation(.easeInOut(duration: 0.2)) {
            viewModel.activeTab = tab
        }
    }

    var body: some View {
        HStack(spacing: 0) {
            ForEach(LauncherViewModel.Tab.allCases, id: \.self) { tab in
                _buildTabButton(tab)
            }
        }
        .background(Color.black.opacity(0.5))
        .clipShape(RoundedRectangle(cornerRadius: 6))
        .overlay(RoundedRectangle(cornerRadius: 6).stroke(accent.opacity(0.3), lineWidth: 1))
    }

    private func _buildTabButton(_ tab: LauncherViewModel.Tab) -> some View {
        let isActive = viewModel.activeTab == tab

        return Button(action: { select(tab) }) {
            HStack(spacing: 8) {
                Image(systemName: tab.iconName)
                    .font(.system(size: 13))
                Text(tab.title)
                    .font(.system(size: 12, weight: .bold, design: .monospaced))
            }
            .foregroundColor(isActive ? .white : .white.opacity(0.4))
            .padding(.horizontal, 24)
            .padding(.vertical, 10)
            .frame(maxWidth: .infinity)
            .background(isActive ? accent.opacity(0.25) : Color.clear)
            .contentShape(Rectangle())
        }
        .buttonStyle(PlainButtonStyle())
    }
}

extension LauncherViewModel.Tab {
    var title: String {
        switch self {
        case .steam: return L10n.tab.steam
        case .local: return L10n.tab.local
        }
    }

    var iconName: String {
        switch self {
        case .steam: return "arrow.down.circle.fill"
        case .local: return "folder.fill"
        }
    }
}
