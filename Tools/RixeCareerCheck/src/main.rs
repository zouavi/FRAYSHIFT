#![forbid(unsafe_code)]

use rixe_career_check::{MAX_BYTES, SaveError, validate};
use std::{env, fs::File, io::Read, process::ExitCode};

fn main() -> ExitCode {
    let mut args = env::args_os().skip(1);
    let Some(path) = args.next().filter(|_| args.next().is_none()) else {
        eprintln!("Usage: rixe-career-check <copied Career.txt or Career.bak>");
        return ExitCode::from(2);
    };
    let mut bytes = Vec::new();
    let read = (|| {
        if !std::fs::metadata(&path)?.is_file() {
            return Err(std::io::Error::other("expected a regular file"));
        }
        File::open(path)?
            .take((MAX_BYTES + 1) as u64)
            .read_to_end(&mut bytes)
    })();
    if let Err(error) = read {
        eprintln!("Cannot read save: {error}");
        return ExitCode::from(2);
    }
    match validate(&bytes) {
        Ok(counters) => {
            println!("Valid v1 career save: {} counters.", counters.len());
            ExitCode::SUCCESS
        }
        Err(SaveError::NewerVersion(version)) => {
            eprintln!("Unsupported career save version {version}; left untouched.");
            ExitCode::from(3)
        }
        Err(error) => {
            eprintln!("Not a valid canonical v1 career save: {error:?}.");
            ExitCode::from(1)
        }
    }
}
