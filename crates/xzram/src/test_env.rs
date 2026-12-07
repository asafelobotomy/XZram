//! Tests that point `XZRAM_DATA_DIR` or `XZRAM_ETC_ROOT` at temporary folders. Every change a
//! test makes to the process environment goes through [`TestVars`].

use std::ffi::OsStr;
use std::sync::MutexGuard;

/// The variables a test has set, unset again when it drops, a failing test's included. It
/// holds [`crate::test_env_lock`] for its whole life, so don't take that lock as well.
pub(crate) struct TestVars {
    keys: Vec<&'static str>,
    _lock: MutexGuard<'static, ()>,
}

impl TestVars {
    pub(crate) fn new() -> Self {
        Self {
            keys: Vec::new(),
            _lock: crate::test_env_lock(),
        }
    }

    pub(crate) fn set(&mut self, key: &'static str, value: impl AsRef<OsStr>) {
        // SAFETY: this holds `test_env_lock`, so no two tests change the environment at once.
        // The other test threads read it only through std (`env::var`, `Command`), which
        // synchronises with `set_var` and `remove_var`; nothing in this crate reads it through
        // C (its libc calls are statvfs, fallocate, umask and geteuid).
        unsafe { std::env::set_var(key, value) };
        if !self.keys.contains(&key) {
            self.keys.push(key);
        }
    }
}

impl Drop for TestVars {
    fn drop(&mut self) {
        for key in std::mem::take(&mut self.keys) {
            // SAFETY: as in `set`: the lock is still held (fields drop after this).
            unsafe { std::env::remove_var(key) };
        }
    }
}
