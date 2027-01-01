// SPDX-License-Identifier: MIT
import bb.cascades 1.4

// Newest version first. Every new version gets a section here, in words a user
// understands. English only, not translated.
Container {
    horizontalAlignment: HorizontalAlignment.Fill
    InfoSection {
        title: "0.8.0 (2027-01-01)"
        text: "- About page with Help and Changelog.\n- Feedback form with a category, a subject and a description."
    }
    InfoSection {
        title: "0.7.0 (2026-12-31)"
        text: "- Send feedback by e-mail from the About page."
    }
    InfoSection {
        title: "0.6.5 (2026-12-31)"
        text: "- Fixed: the background check did not find the saved places."
    }
    InfoSection {
        title: "0.6.4 (2026-12-31)"
        text: "- A calmer warning bar.\n- Tidier menus with proper icons."
    }
    InfoSection {
        title: "0.6.0 (2026-12-29)"
        text: "- Pop-up for orange and red warnings."
    }
    InfoSection {
        title: "0.5.0 (2026-12-25)"
        text: "- New warnings appear in the Hub, also while the app is closed."
    }
    InfoSection {
        title: "0.4.0 (2026-12-24)"
        text: "- Official warnings outside Hungary, from MeteoAlarm."
    }
}
