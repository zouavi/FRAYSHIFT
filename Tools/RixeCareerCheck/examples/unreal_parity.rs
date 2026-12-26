//! Compare synthetic Unreal-generated fixtures, never a live profile.
#![forbid(unsafe_code)]

use rixe_career_check::{MAX_BYTES, SaveError, validate};
use std::collections::BTreeMap;
use std::fs::File;
use std::hint::black_box;
use std::io::{self, Read};
use std::path::Path;
use std::time::Instant;

const POPULATED: &str = "populated/Career.txt";
const BACKUP: &str = "populated/Career.bak";
const EMPTY: &str = "empty/Career.txt";
const TRUNCATED: &str = "truncated/Career.txt";
const FUTURE: &str = "future/Career.txt";

fn read_file(path: &Path) -> io::Result<Vec<u8>> {
    let file = File::open(path)?;
    if !file.metadata()?.is_file() {
        return Err(io::Error::other("expected a regular file"));
    }
    let mut bytes = Vec::new();
    file.take((MAX_BYTES + 1) as u64).read_to_end(&mut bytes)?;
    if bytes.len() > MAX_BYTES {
        return Err(io::Error::other("fixture exceeds the size limit"));
    }
    Ok(bytes)
}

fn check_report(report: &str) -> Result<(f64, f64), &'static str> {
    let mut lines = report.lines();
    if lines.next() != Some("schema=1") || lines.next() != Some("cases=5") {
        return Err("missing or unsupported C++ result");
    }
    let timing = |line: Option<&str>, key| {
        line.and_then(|line| line.strip_prefix(key))
            .and_then(|value| value.parse::<f64>().ok())
            .filter(|value| value.is_finite() && *value >= 0.0)
            .ok_or("invalid C++ timing")
    };
    let parse = timing(lines.next(), "parse_us=")?;
    let read_parse = timing(lines.next(), "read_parse_us=")?;
    if lines.next().is_some() {
        return Err("unexpected C++ result fields");
    }
    Ok((parse, read_parse))
}

fn populated_expected() -> BTreeMap<String, u64> {
    let mut expected = BTreeMap::from([("xp".to_owned(), 80)]);
    expected.extend((0..31).map(|index| (format!("stat.{index:02}"), index)));
    expected
}

fn check_cases(root: &Path) -> Result<Vec<u8>, Box<dyn std::error::Error>> {
    let populated = read_file(&root.join(POPULATED))?;
    let actual = validate(&populated).map_err(|error| format!("{POPULATED}: {error:?}"))?;
    let expected = populated_expected();
    if actual.len() != expected.len()
        || !actual
            .iter()
            .all(|(&key, value)| expected.get(key) == Some(value))
    {
        return Err(format!("{POPULATED}: unexpected counters").into());
    }
    let backup = read_file(&root.join(BACKUP))?;
    if validate(&backup) != Ok(BTreeMap::from([("xp", 70)])) {
        return Err(format!("{BACKUP}: unexpected counters or parse error").into());
    }
    if validate(&read_file(&root.join(EMPTY))?) != Ok(BTreeMap::new()) {
        return Err(format!("{EMPTY}: unexpected counters or parse error").into());
    }
    if validate(&read_file(&root.join(TRUNCATED))?) != Err(SaveError::Checksum) {
        return Err(format!("{TRUNCATED}: expected a checksum error").into());
    }
    if validate(&read_file(&root.join(FUTURE))?) != Err(SaveError::NewerVersion(99)) {
        return Err(format!("{FUTURE}: expected version 99 to be unsupported").into());
    }
    Ok(populated)
}

fn median_micros(
    path: &Path,
    bytes: &[u8],
    read_file_each_time: bool,
) -> Result<f64, Box<dyn std::error::Error>> {
    const ITERATIONS: u32 = 2000;
    let mut times = [0.0_f64; 5];
    // Warm both the file and validator even if this stage is run independently.
    let warm = read_file(path)?;
    if warm != bytes {
        return Err("fixture changed between validation and timing".into());
    }
    for time in &mut times {
        let start = Instant::now();
        for _ in 0..ITERATIONS {
            let from_disk;
            let input = if read_file_each_time {
                from_disk = std::fs::read(path)?;
                &from_disk
            } else {
                bytes
            };
            let counters = validate(black_box(input))
                .map_err(|error| format!("fixture failed during timing: {error:?}"))?;
            if black_box(counters).len() != 32 {
                return Err("unexpected counter count during timing".into());
            }
        }
        *time = start.elapsed().as_secs_f64() * 1e6 / f64::from(ITERATIONS);
    }
    times.sort_by(f64::total_cmp);
    Ok(times[2])
}

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut args = std::env::args_os().skip(1);
    let Some(root) = args.next().filter(|_| args.next().is_none()) else {
        return Err("Usage: unreal_parity <RIXE_CAREER_PARITY_DIR>".into());
    };
    let root = Path::new(&root);
    let report = read_file(&root.join("cpp-result.txt"))?;
    let (cpp_parse, cpp_read_parse) = check_report(std::str::from_utf8(&report)?)?;
    let bytes = check_cases(root)?;
    let path = root.join(POPULATED);
    let rust_parse = median_micros(&path, &bytes, false)?;
    let rust_read_parse = median_micros(&path, &bytes, true)?;
    println!("5 synthetic cases passed; counters and rejection status agree.");
    println!("Median wall time in us/call, 5 batches of 2000 (warm cache):");
    println!("  Parse only:       C++ {cpp_parse:.3} / Rust {rust_parse:.3}");
    println!("  Read then parse:  C++ {cpp_read_parse:.3} / Rust {rust_read_parse:.3}");
    println!("Diagnostic only: no memory, process-start, FFI or game-loading measurement.");
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn report_must_be_complete_and_finite() {
        assert_eq!(
            check_report("schema=1\ncases=5\nparse_us=1.5\nread_parse_us=2.5\n"),
            Ok((1.5, 2.5))
        );
        assert!(check_report("schema=1\ncases=5\nparse_us=NaN\nread_parse_us=1\n").is_err());
        assert!(check_report("schema=1\ncases=4\nparse_us=1\nread_parse_us=2\n").is_err());
        assert!(check_report("schema=1\ncases=5\nparse_us=1\n").is_err());
    }
}
