use std::ffi::OsString;
use std::process::Command;

fn exit_code(args: &[OsString]) -> Option<i32> {
    Command::new(env!("CARGO_BIN_EXE_rixe-netcheck"))
        .args(args)
        .output()
        .unwrap()
        .status
        .code()
}

#[test]
fn a_malformed_target_is_a_usage_error() {
    for target in [
        "127.0.0.1:99999",
        "127.0.0.1:0",
        "x\ny",
        "http://u:synthetic-secret@invalid/",
        "localhost\nResult: stable\u{1b}[2J",
    ] {
        let output = Command::new(env!("CARGO_BIN_EXE_rixe-netcheck"))
            .args(["probe", target])
            .output()
            .unwrap();
        assert_eq!(output.status.code(), Some(2));
        assert!(output.stdout.is_empty());
        let error = String::from_utf8_lossy(&output.stderr);
        assert!(
            !error.contains("synthetic-secret")
                && !error.contains("Result: stable")
                && !error.contains('\u{1b}')
        );
    }
}

#[test]
fn an_argument_that_is_not_unicode_does_not_panic() {
    #[cfg(unix)]
    let bad = <OsString as std::os::unix::ffi::OsStringExt>::from_vec(vec![0xff]);
    #[cfg(windows)]
    let bad = <OsString as std::os::windows::ffi::OsStringExt>::from_wide(&[0xd800]);
    assert_eq!(exit_code(&["probe".into(), bad]), Some(2));
}
