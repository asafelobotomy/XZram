//! Configuration snapshots: create, list, restore, and prune.

pub mod create;
pub(crate) mod fstab;
pub mod index;
pub mod paths;
pub mod restore;
mod restore_steps;
pub mod types;

pub use create::*;
pub use index::*;
pub use paths::*;
pub use restore::*;
pub use types::*;

/// A snapshot test's state store and `/etc`: temporary folders that `XZRAM_DATA_DIR` and
/// `XZRAM_ETC_ROOT` point at while it lives.
#[cfg(test)]
pub(crate) struct TestEnv {
    pub(crate) _data: tempfile::TempDir,
    pub(crate) _etc: tempfile::TempDir,
    _vars: crate::test_env::TestVars,
}

#[cfg(test)]
pub(crate) fn test_env() -> TestEnv {
    let mut vars = crate::test_env::TestVars::new();
    let data = tempfile::tempdir().unwrap();
    let etc = tempfile::tempdir().unwrap();
    vars.set("XZRAM_DATA_DIR", data.path());
    vars.set("XZRAM_ETC_ROOT", etc.path());
    TestEnv {
        _data: data,
        _etc: etc,
        _vars: vars,
    }
}
