mod dbus;
mod privileged;

use anyhow::Result;

#[tokio::main]
async fn main() -> Result<()> {
    // Asked in a terminal: answer and leave, without touching the system bus.
    match std::env::args().nth(1).as_deref() {
        Some("-V" | "--version") => {
            println!("xzramd {}", env!("CARGO_PKG_VERSION"));
            return Ok(());
        }
        Some("-h" | "--help") => {
            println!(
                "xzramd: XZram's system service (io.github.XZram1 on the system bus).\n\
                 systemd and D-Bus start it; it takes no arguments. The command line is `xzram`."
            );
            return Ok(());
        }
        _ => {}
    }
    // uQ's log format and a crash record on a panic (uQ's native/uq-diag).
    xzram::uq_diag::init("xzramd", "warn");

    dbus::serve().await
}
