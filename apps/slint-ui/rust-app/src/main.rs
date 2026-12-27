slint::include_modules!();
fn main() -> Result<(), slint::PlatformError> {
    let args: Vec<String> = std::env::args().collect();
    if args.iter().any(|a| a == "--installer") {
        InstallerWindow::new()?.run()
    } else if args.iter().any(|a| a == "--topbar") {
        TopBar::new()?.run()
    } else if args.iter().any(|a| a == "--candidate") {
        CandidateWindow::new()?.run()
    } else {
        let ui = SettingsWindow::new()?;
        let weak = ui.as_weak();
        ui.on_cancel(move || { let _ = weak.upgrade().map(|u| u.hide()); });
        ui.run()
    }
}
