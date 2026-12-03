use std::path::PathBuf;

use crate::apply::ZramConfig;
use crate::backend::ZramBackendTrait;
use crate::config::{ZramGeneratorConf, parse_zram_generator_conf, write_zram_generator_conf};
use crate::detect::find_zram_generator_config;
use crate::error::{Result, XzramError};
use crate::snapshot::paths::{ZRAM_CONF, etc_path};

const FALLBACK_CONFIG_PATH: &str = "/etc/systemd/zram-generator.conf";

pub struct ZramGeneratorBackend;

impl ZramGeneratorBackend {
    fn managed_config_path() -> PathBuf {
        etc_path(ZRAM_CONF)
    }

    fn read_path(&self) -> PathBuf {
        if std::env::var_os("XZRAM_ETC_ROOT").is_some() {
            return Self::managed_config_path();
        }
        find_zram_generator_config()
            .map(PathBuf::from)
            .unwrap_or_else(|| PathBuf::from(FALLBACK_CONFIG_PATH))
    }

    fn write_path(&self) -> PathBuf {
        Self::managed_config_path()
    }

    fn read_config(&self) -> Result<ZramGeneratorConf> {
        let path = self.read_path();
        if path.exists() {
            parse_zram_generator_conf(&path)
        } else {
            Ok(ZramGeneratorConf::default())
        }
    }
}

impl crate::backend::SwapBackend for ZramGeneratorBackend {
    fn name(&self) -> &'static str {
        "systemd-zram-generator"
    }

    fn is_available(&self) -> bool {
        crate::which::command_exists("systemctl")
    }
}

impl ZramBackendTrait for ZramGeneratorBackend {
    fn show(&self) -> Result<Option<ZramConfig>> {
        let conf = self.read_config()?;
        Ok(conf.devices.into_iter().next().map(|d| ZramConfig {
            device: d.name,
            zram_size: d.zram_size,
            zram_resident_limit: d.zram_resident_limit,
            compression_algorithm: d.compression_algorithm,
            swap_priority: d.swap_priority,
            fs_type: d.fs_type,
            mount_point: d.mount_point,
        }))
    }

    fn configure(&self, config: &ZramConfig) -> Result<()> {
        crate::validation::validate_zram_config(config)?;
        let device = crate::config::ZramDeviceSection {
            name: config.device.clone(),
            zram_size: config.zram_size.clone(),
            zram_resident_limit: config.zram_resident_limit.clone(),
            compression_algorithm: config.compression_algorithm.clone(),
            swap_priority: config.swap_priority,
            fs_type: config.fs_type.clone(),
            mount_point: config.mount_point.clone(),
            extra: Vec::new(),
        };

        // A config we can't read must stop the change: writing only this device would
        // drop every other section in the file.
        let mut conf = self.read_config()?;
        if let Some(idx) = conf.devices.iter().position(|d| d.name == device.name) {
            // Keep keys xzram doesn't model (writeback-device, options, ...).
            conf.devices[idx] = conf.devices[idx].merged_with(device);
        } else {
            conf.devices.push(device);
        }

        write_zram_generator_conf(&self.write_path(), &conf)
    }

    fn disable(&self) -> Result<()> {
        let hermetic = std::env::var_os("XZRAM_ETC_ROOT").is_some();
        let mut errors: Vec<String> = Vec::new();

        // Tear down every live device; one busy device must not stop the others (or the
        // override below) from being handled.
        if !hermetic {
            for i in 0..8 {
                let name = format!("zram{i}");
                if let Err(e) = crate::apply::stop_zram_setup_unit(&name) {
                    errors.push(format!("{name}: {e}"));
                }
            }
        }

        // Empty /etc override disables zram-generator even when vendor config exists,
        // so devices that failed to stop now stay off after the next reboot.
        let path = self.write_path();
        if let Err(e) = crate::fsutil::atomic_write(&path, b"", 0o644) {
            errors.push(format!("write {}: {e}", path.display()));
        }

        if !hermetic && let Err(e) = crate::apply::run_systemctl(&["daemon-reload"]) {
            errors.push(e.to_string());
        }

        if errors.is_empty() {
            Ok(())
        } else {
            Err(XzramError::Command(format!(
                "zram disable incomplete: {}",
                errors.join("; ")
            )))
        }
    }

    fn disable_at_boot(&self) -> Result<()> {
        // Same empty /etc override as `disable`, but running devices are left alone.
        crate::fsutil::atomic_write(&self.write_path(), b"", 0o644)?;
        Ok(())
    }

    fn apply(&self) -> Result<()> {
        if std::env::var_os("XZRAM_ETC_ROOT").is_some() {
            return Ok(());
        }
        crate::apply::run_systemctl(&["daemon-reload"])?;

        let conf = self.read_config()?;
        for device in &conf.devices {
            crate::apply::restart_zram_setup_unit(&device.name)?;
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::backend::SwapBackend;
    use std::fs;

    #[test]
    fn backend_name() {
        let b = ZramGeneratorBackend;
        assert_eq!(b.name(), "systemd-zram-generator");
    }

    #[test]
    fn managed_path_honors_etc_root() {
        let _guard = crate::test_env_lock();
        let etc = tempfile::tempdir().unwrap();
        // FIXME: Audit that the environment access only happens in single-threaded code.
        unsafe { std::env::set_var("XZRAM_ETC_ROOT", etc.path()) };
        let path = ZramGeneratorBackend::managed_config_path();
        assert!(path.starts_with(etc.path()));
        assert!(path.ends_with(std::path::Path::new("systemd/zram-generator.conf")));
        // FIXME: Audit that the environment access only happens in single-threaded code.
        unsafe { std::env::remove_var("XZRAM_ETC_ROOT") };
    }

    #[test]
    fn disable_at_boot_writes_override_only() {
        let _guard = crate::test_env_lock();
        let etc = tempfile::tempdir().unwrap();
        // FIXME: Audit that the environment access only happens in single-threaded code.
        unsafe { std::env::set_var("XZRAM_ETC_ROOT", etc.path()) };
        let conf = etc.path().join("systemd/zram-generator.conf");
        fs::create_dir_all(conf.parent().unwrap()).unwrap();
        fs::write(&conf, "[zram0]\nzram-size = ram / 2\n").unwrap();
        let result = ZramGeneratorBackend.disable_at_boot();
        let content = fs::read_to_string(&conf).unwrap();
        // FIXME: Audit that the environment access only happens in single-threaded code.
        unsafe { std::env::remove_var("XZRAM_ETC_ROOT") };
        result.unwrap();
        assert!(content.is_empty());
    }

    #[test]
    fn disable_writes_empty_override_under_etc_root() {
        let _guard = crate::test_env_lock();
        let etc = tempfile::tempdir().unwrap();
        // FIXME: Audit that the environment access only happens in single-threaded code.
        unsafe { std::env::set_var("XZRAM_ETC_ROOT", etc.path()) };
        let conf = etc.path().join("systemd/zram-generator.conf");
        fs::create_dir_all(conf.parent().unwrap()).unwrap();
        fs::write(&conf, "[zram0]\nzram-size = ram / 2\n").unwrap();
        let result = ZramGeneratorBackend.disable();
        let content = fs::read_to_string(&conf).unwrap();
        // FIXME: Audit that the environment access only happens in single-threaded code.
        unsafe { std::env::remove_var("XZRAM_ETC_ROOT") };
        result.unwrap();
        assert!(content.is_empty());
    }

    #[test]
    fn configure_keeps_other_sections_and_unmodeled_keys() {
        let _guard = crate::test_env_lock();
        let etc = tempfile::tempdir().unwrap();
        // FIXME: Audit that the environment access only happens in single-threaded code.
        unsafe { std::env::set_var("XZRAM_ETC_ROOT", etc.path()) };
        let conf = etc.path().join("systemd/zram-generator.conf");
        fs::create_dir_all(conf.parent().unwrap()).unwrap();
        fs::write(
            &conf,
            "[zram0]\nzram-size = ram / 2\ncompression-algorithm = zstd(level=3)\n\
             writeback-device = /dev/sdb2\n\n[zram1]\nzram-size = 512\nfs-type = ext4\n\
             mount-point = /var/tmp\n",
        )
        .unwrap();
        let result = ZramGeneratorBackend.configure(&ZramConfig {
            device: "zram0".into(),
            zram_size: Some("min(ram, 16384)".into()),
            zram_resident_limit: None,
            compression_algorithm: Some("zstd".into()),
            swap_priority: Some(100),
            fs_type: None,
            mount_point: None,
        });
        let content = fs::read_to_string(&conf).unwrap();
        // FIXME: Audit that the environment access only happens in single-threaded code.
        unsafe { std::env::remove_var("XZRAM_ETC_ROOT") };
        result.unwrap();
        assert!(
            content.contains("zram-size = min(ram, 16384)\n"),
            "{content}"
        );
        assert!(
            content.contains("writeback-device = /dev/sdb2\n"),
            "{content}"
        );
        assert!(content.contains("[zram1]\nzram-size = 512\n"), "{content}");
        assert!(content.contains("mount-point = /var/tmp\n"), "{content}");
    }
}
