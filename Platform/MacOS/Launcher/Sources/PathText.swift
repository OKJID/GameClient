import SwiftUI

enum PathText {
    private static let placeholder = "%@"
    private static let noBreakSpace = "\u{00A0}"
    private static let wordJoiner = "\u{2060}"

    static func make(_ format: String, path: String, textColor: Color, pathColor: Color) -> Text {
        let parts = format.components(separatedBy: placeholder)
        guard parts.count == 2 else {
            return Text(String(format: format, path)).foregroundColor(textColor)
        }

        return Text(parts[0]).foregroundColor(textColor)
            + Text(unbreakable(path)).foregroundColor(pathColor).underline()
            + Text(parts[1]).foregroundColor(textColor)
    }

    private static func unbreakable(_ path: String) -> String {
        path
            .replacingOccurrences(of: " ", with: noBreakSpace)
            .replacingOccurrences(of: "/", with: wordJoiner + "/" + wordJoiner)
    }
}
