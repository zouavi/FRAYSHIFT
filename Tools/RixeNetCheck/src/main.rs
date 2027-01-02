#![forbid(unsafe_code)]

use rixe_netcheck::{
    DEFAULT_COUNT, DEFAULT_INTERVAL_MS, DEFAULT_PORT, DEFAULT_TIMEOUT_MS, MAX_COUNT,
    MAX_INTERVAL_MS, MAX_REPLIES_PER_SEC, MAX_TIMEOUT_MS, MIN_COUNT, MIN_INTERVAL_MS,
    MIN_TIMEOUT_MS, ProbeConfig, ProbeResult, Verdict, check_target, format_report, probe, resolve,
    serve, to_json,
};
use std::net::{SocketAddr, UdpSocket};
use std::process::ExitCode;
use std::sync::Arc;
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::Duration;

fn usage() -> String {
    format!(
        "rixe-netcheck: optional connection check before joining a game (spec 61)

USAGE
  rixe-netcheck probe TARGET [--count N] [--interval-ms N] [--timeout-ms N] [--json]
      Send a few small UDP probes to a diagnostic responder and report packet loss,
      round-trip time and jitter. TARGET is HOST[:PORT] (default port {DEFAULT_PORT}).
      Defaults: {DEFAULT_COUNT} probes, {DEFAULT_INTERVAL_MS} ms apart, {DEFAULT_TIMEOUT_MS} ms timeout.
      Kept light on purpose: {MIN_COUNT}-{MAX_COUNT} probes of 32 bytes, interval {MIN_INTERVAL_MS}-{MAX_INTERVAL_MS} ms,
      timeout {MIN_TIMEOUT_MS}-{MAX_TIMEOUT_MS} ms.
  rixe-netcheck echo [--bind ADDR] [--max-runtime SECS]
      Run the diagnostic responder (UDP). By default it listens on this PC only
      (127.0.0.1:{DEFAULT_PORT}); other players can reach it only with --bind 0.0.0.0:{DEFAULT_PORT}
      and that port open in the firewall and the router. Answers
      valid probes with a packet of the same size, at most {MAX_REPLIES_PER_SEC} per second in total.
      Stores and prints no address. Runs until stopped, or for --max-runtime seconds.

The result is about the path to the responder, not the game itself. It never blocks you
from joining a game.

EXIT CODES (probe)  0 stable  1 variable or degraded  3 test unavailable  2 usage or error
EXIT CODES (echo)   0 stopped normally  2 usage or error"
    )
}

fn fail(msg: &str) -> ExitCode {
    eprintln!("error: {msg}");
    ExitCode::from(2)
}

fn main() -> ExitCode {
    // `args()` panics on an argument that is not valid Unicode.
    let Ok(args) = std::env::args_os()
        .skip(1)
        .map(std::ffi::OsString::into_string)
        .collect::<Result<Vec<String>, _>>()
    else {
        return fail("arguments must be valid Unicode");
    };
    match args.first().map(String::as_str) {
        Some("probe") => cmd_probe(&args[1..]),
        Some("echo") => cmd_echo(&args[1..]),
        Some("-h" | "--help" | "help") => {
            println!("{}", usage());
            ExitCode::SUCCESS
        }
        _ => {
            eprintln!("{}", usage());
            ExitCode::from(2)
        }
    }
}

fn number<T: std::str::FromStr>(flag: &str, value: Option<&String>) -> Result<T, String> {
    value
        .ok_or_else(|| format!("{flag} needs a value"))?
        .parse()
        .map_err(|_| format!("{flag} needs a whole number"))
}

fn cmd_probe(args: &[String]) -> ExitCode {
    let (mut target, mut json) = (None, false);
    let (mut count, mut interval, mut timeout) =
        (DEFAULT_COUNT, DEFAULT_INTERVAL_MS, DEFAULT_TIMEOUT_MS);
    let mut it = args.iter();
    while let Some(a) = it.next() {
        let parsed = match a.as_str() {
            "--count" => number(a, it.next()).map(|v| count = v),
            "--interval-ms" => number(a, it.next()).map(|v| interval = v),
            "--timeout-ms" => number(a, it.next()).map(|v| timeout = v),
            "--json" => {
                json = true;
                Ok(())
            }
            _ if target.is_none() && !a.starts_with('-') => {
                target = Some(a.clone());
                Ok(())
            }
            _ => Err(format!("unexpected argument {a:?}\n{}", usage())),
        };
        if let Err(e) = parsed {
            return fail(&e);
        }
    }
    let Some(target) = target else {
        return fail(&format!("probe needs a TARGET\n{}", usage()));
    };
    let cfg = match ProbeConfig::new(count, interval, timeout) {
        Ok(c) => c,
        Err(e) => return fail(&e),
    };
    if let Err(e) = check_target(&target) {
        return fail(&e);
    }
    let result = match resolve(&target) {
        Ok(addr) => probe(addr, &cfg),
        // No network, or an unknown name: the test is unavailable, the tool did not fail.
        Err(e) => ProbeResult::not_run(target, e),
    };
    if json {
        print!("{}", to_json(&result));
    } else {
        print!("{}", format_report(&result));
    }
    match result.verdict {
        Verdict::Stable => ExitCode::SUCCESS,
        Verdict::Variable | Verdict::Degraded => ExitCode::from(1),
        Verdict::Unavailable => ExitCode::from(3),
    }
}

fn cmd_echo(args: &[String]) -> ExitCode {
    let mut bind: SocketAddr = ([127, 0, 0, 1], DEFAULT_PORT).into();
    let mut max_runtime: Option<u64> = None;
    let mut it = args.iter();
    while let Some(a) = it.next() {
        match a.as_str() {
            "--bind" => match it.next().map(|v| v.parse()) {
                Some(Ok(addr)) => bind = addr,
                _ => return fail("--bind needs an address such as 0.0.0.0:7778"),
            },
            "--max-runtime" => match number("--max-runtime", it.next()) {
                Ok(v) => max_runtime = Some(v),
                Err(e) => return fail(&e),
            },
            _ => return fail(&format!("unexpected argument {a:?}\n{}", usage())),
        }
    }
    let socket = match UdpSocket::bind(bind) {
        Ok(s) => s,
        Err(e) => return fail(&format!("cannot listen on {bind}: {e}")),
    };
    let stop = Arc::new(AtomicBool::new(false));
    if let Some(secs) = max_runtime {
        let flag = Arc::clone(&stop);
        std::thread::spawn(move || {
            std::thread::sleep(Duration::from_secs(secs));
            flag.store(true, Ordering::Relaxed);
        });
    }
    let reach = if bind.ip().is_loopback() {
        "Only this PC can reach it; use --bind 0.0.0.0:7778 for other players."
    } else {
        "Other PCs can reach it if the firewall and the router let this UDP port through."
    };
    println!(
        "Diagnostic responder listening on {bind} (UDP). {reach}\nNo address is stored or printed. Stop with Ctrl+C."
    );
    match serve(&socket, &stop, MAX_REPLIES_PER_SEC) {
        Ok(s) => {
            println!(
                "Stopped. Answered {} probes; ignored {} invalid packets and {} over the rate limit.",
                s.replied, s.ignored_invalid, s.ignored_rate_limited
            );
            ExitCode::SUCCESS
        }
        Err(e) => fail(&format!("responder stopped: {e}")),
    }
}
