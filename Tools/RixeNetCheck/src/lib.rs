//! Optional connection check before joining a game (spec 61).
//!
//! The tool sends a few small UDP probes to a diagnostic responder and reports
//! packet loss, round-trip time and jitter. It measures the path to that
//! responder only, never the game itself. It has no dependency, keeps no log
//! and talks to no publisher service: the responder is `rixe-netcheck echo`,
//! run by a host player or a community server operator.
//!
//! Wire format (32 bytes, both directions, so a reply is never larger than the
//! request it answers): magic `RXNC`, version, kind, 2 reserved bytes, session
//! id (u32 big endian), sequence number (u32 big endian), zero padding.
//!
//! The classification thresholds are provisional. They have not been validated
//! on real networks (spec 61, validation criteria).

#![forbid(unsafe_code)]

use std::io::{self, ErrorKind};
use std::net::{IpAddr, Ipv6Addr, SocketAddr, ToSocketAddrs, UdpSocket};
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

/// Default responder port. 7777 is the game's own UDP port and cannot be shared.
pub const DEFAULT_PORT: u16 = 7778;
pub const PACKET_LEN: usize = 32;

const MAGIC: [u8; 4] = *b"RXNC";
const VERSION: u8 = 1;
const KIND_PROBE: u8 = 1;
const KIND_REPLY: u8 = 2;

/// Light by design (spec 61.3): at most 50 probes of 32 bytes, 50 ms apart or more.
pub const MIN_COUNT: u32 = 5;
pub const MAX_COUNT: u32 = 50;
pub const MIN_INTERVAL_MS: u64 = 50;
pub const MAX_INTERVAL_MS: u64 = 2_000;
pub const MIN_TIMEOUT_MS: u64 = 100;
pub const MAX_TIMEOUT_MS: u64 = 5_000;
pub const DEFAULT_COUNT: u32 = 20;
pub const DEFAULT_INTERVAL_MS: u64 = 100;
pub const DEFAULT_TIMEOUT_MS: u64 = 1_000;

/// The responder answers at most this many probes per second in total. It keeps
/// no per-address state, so it cannot be used as a meaningful traffic reflector.
pub const MAX_REPLIES_PER_SEC: u32 = 500;

/// Provisional thresholds (not validated on real networks).
pub const STABLE_MAX_LOSS_PCT: f64 = 1.0;
pub const STABLE_MAX_JITTER_MS: f64 = 15.0;
pub const STABLE_MAX_SPREAD_MS: f64 = 100.0;
pub const DEGRADED_MIN_LOSS_PCT: f64 = 5.0;
pub const DEGRADED_MIN_JITTER_MS: f64 = 40.0;
/// Like the two above, the limit of the connection warning shown during a match
/// (`RixeNetStatsSubsystem`), so that both tools say the same thing.
pub const DEGRADED_MIN_RTT_MS: f64 = 200.0;

/// Larger than any UDP datagram: on Windows, a datagram that does not fit in the
/// buffer is an error, which a stranger could use to stop the responder.
const BUFFER_LEN: usize = 65_536;
/// The responder gives up after this many receive errors in a row (about 5 s).
const MAX_ERRORS_IN_A_ROW: u32 = 100;

// ---------------------------------------------------------------- wire format

fn encode(kind: u8, session: u32, seq: u32) -> [u8; PACKET_LEN] {
    let mut p = [0u8; PACKET_LEN];
    p[..4].copy_from_slice(&MAGIC);
    p[4] = VERSION;
    p[5] = kind;
    p[8..12].copy_from_slice(&session.to_be_bytes());
    p[12..16].copy_from_slice(&seq.to_be_bytes());
    p
}

struct Header {
    kind: u8,
    session: u32,
    seq: u32,
}

fn decode(buf: &[u8]) -> Option<Header> {
    if buf.len() != PACKET_LEN || buf[..4] != MAGIC || buf[4] != VERSION {
        return None;
    }
    Some(Header {
        kind: buf[5],
        session: u32::from_be_bytes(buf[8..12].try_into().ok()?),
        seq: u32::from_be_bytes(buf[12..16].try_into().ok()?),
    })
}

/// ICMP "port unreachable" shows up as one of these on a UDP socket
/// (`ConnectionRefused` on Unix, `ConnectionReset` on Windows).
fn is_icmp_error(e: &io::Error) -> bool {
    matches!(
        e.kind(),
        ErrorKind::ConnectionRefused | ErrorKind::ConnectionReset
    )
}

fn is_timeout(e: &io::Error) -> bool {
    matches!(e.kind(), ErrorKind::WouldBlock | ErrorKind::TimedOut)
}

// -------------------------------------------------------------------- results

#[derive(Debug, Clone, PartialEq)]
pub struct Stats {
    pub sent: u32,
    pub received: u32,
    pub loss_percent: f64,
    pub rtt_min_ms: Option<f64>,
    pub rtt_avg_ms: Option<f64>,
    pub rtt_max_ms: Option<f64>,
    /// Mean absolute difference between the round-trip times of consecutive
    /// answered probes. `None` with fewer than two answers.
    pub jitter_ms: Option<f64>,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Verdict {
    Stable,
    Variable,
    Degraded,
    /// No answer at all: shown as "test unavailable", never as a made-up score.
    Unavailable,
}

impl Verdict {
    pub fn as_str(self) -> &'static str {
        match self {
            Verdict::Stable => "stable",
            Verdict::Variable => "variable",
            Verdict::Degraded => "degraded",
            Verdict::Unavailable => "unavailable",
        }
    }
}

/// `samples[i]` is the round-trip time of probe `i`, or `None` if it was lost.
pub fn summarize(samples: &[Option<Duration>]) -> Stats {
    let sent = samples.len() as u32;
    let rtts: Vec<f64> = samples
        .iter()
        .flatten()
        .map(|d| d.as_secs_f64() * 1000.0)
        .collect();
    let received = rtts.len() as u32;
    let loss_percent = if sent == 0 {
        0.0
    } else {
        f64::from(sent - received) * 100.0 / f64::from(sent)
    };
    let (min, avg, max) = if rtts.is_empty() {
        (None, None, None)
    } else {
        (
            rtts.iter().copied().reduce(f64::min),
            Some(rtts.iter().sum::<f64>() / rtts.len() as f64),
            rtts.iter().copied().reduce(f64::max),
        )
    };
    let jitter = (rtts.len() >= 2).then(|| {
        rtts.windows(2).map(|w| (w[1] - w[0]).abs()).sum::<f64>() / (rtts.len() - 1) as f64
    });
    Stats {
        sent,
        received,
        loss_percent,
        rtt_min_ms: min,
        rtt_avg_ms: avg,
        rtt_max_ms: max,
        jitter_ms: jitter,
    }
}

fn spread_ms(s: &Stats) -> Option<f64> {
    Some(s.rtt_max_ms? - s.rtt_min_ms?)
}

pub fn classify(s: &Stats) -> Verdict {
    if s.received == 0 {
        return Verdict::Unavailable;
    }
    if s.loss_percent > DEGRADED_MIN_LOSS_PCT
        || s.jitter_ms.is_some_and(|j| j > DEGRADED_MIN_JITTER_MS)
        || s.rtt_avg_ms.is_some_and(|d| d > DEGRADED_MIN_RTT_MS)
    {
        return Verdict::Degraded;
    }
    let calm_jitter = s.jitter_ms.is_some_and(|j| j <= STABLE_MAX_JITTER_MS);
    let calm_spread = spread_ms(s).is_some_and(|d| d <= STABLE_MAX_SPREAD_MS);
    if s.loss_percent <= STABLE_MAX_LOSS_PCT && calm_jitter && calm_spread {
        Verdict::Stable
    } else {
        Verdict::Variable
    }
}

/// Short, plain explanations of what pushed the result away from "stable".
pub fn reasons(s: &Stats) -> Vec<String> {
    let mut out = Vec::new();
    if s.received == 0 {
        return out;
    }
    if s.loss_percent > STABLE_MAX_LOSS_PCT {
        out.push(format!(
            "{:.1}% of the probes got no answer (packet loss).",
            s.loss_percent
        ));
    }
    if let Some(d) = s.rtt_avg_ms
        && d > DEGRADED_MIN_RTT_MS
    {
        out.push(format!(
            "Answers take long to come back ({d:.0} ms on average)."
        ));
    }
    match s.jitter_ms {
        None => out.push("Too few answers to measure jitter.".to_string()),
        Some(j) if j > STABLE_MAX_JITTER_MS => out.push(format!(
            "Response times change a lot from one packet to the next (jitter {j:.1} ms)."
        )),
        Some(_) => {}
    }
    if let Some(d) = spread_ms(s)
        && d > STABLE_MAX_SPREAD_MS
    {
        out.push(format!(
            "Latency spikes: the slowest answer was {d:.0} ms slower than the fastest."
        ));
    }
    out
}

// ------------------------------------------------------------------- the probe

#[derive(Debug, Clone)]
pub struct ProbeConfig {
    count: u32,
    interval: Duration,
    timeout: Duration,
}

impl ProbeConfig {
    pub fn new(count: u32, interval_ms: u64, timeout_ms: u64) -> Result<Self, String> {
        if !(MIN_COUNT..=MAX_COUNT).contains(&count) {
            return Err(format!("count must be {MIN_COUNT}-{MAX_COUNT}"));
        }
        if !(MIN_INTERVAL_MS..=MAX_INTERVAL_MS).contains(&interval_ms) {
            return Err(format!(
                "interval must be {MIN_INTERVAL_MS}-{MAX_INTERVAL_MS} ms (the check is kept light on purpose)"
            ));
        }
        if !(MIN_TIMEOUT_MS..=MAX_TIMEOUT_MS).contains(&timeout_ms) {
            return Err(format!(
                "timeout must be {MIN_TIMEOUT_MS}-{MAX_TIMEOUT_MS} ms"
            ));
        }
        Ok(Self {
            count,
            interval: Duration::from_millis(interval_ms),
            timeout: Duration::from_millis(timeout_ms),
        })
    }

    pub fn count(&self) -> u32 {
        self.count
    }
}

impl Default for ProbeConfig {
    fn default() -> Self {
        Self::new(DEFAULT_COUNT, DEFAULT_INTERVAL_MS, DEFAULT_TIMEOUT_MS).expect("valid defaults")
    }
}

#[derive(Debug, Clone)]
pub struct ProbeResult {
    pub target: String,
    pub samples: Vec<Option<Duration>>,
    pub stats: Stats,
    pub verdict: Verdict,
    /// The network answered with "port unreachable" at least once.
    pub port_unreachable_seen: bool,
    /// Why probes could not leave or answers could not be read (no network, no route,
    /// unknown name), if that happened.
    pub network_error: Option<String>,
    pub elapsed: Duration,
}

impl ProbeResult {
    /// The check could not start: nothing was sent, so nothing is measured.
    pub fn not_run(target: String, why: String) -> Self {
        Self {
            target,
            samples: Vec::new(),
            stats: summarize(&[]),
            verdict: Verdict::Unavailable,
            port_unreachable_seen: false,
            network_error: Some(why),
            elapsed: Duration::ZERO,
        }
    }
}

enum Target<'a> {
    Literal(SocketAddr),
    Lookup(&'a str, u16),
}

/// An address that designates one PC (not "any", multicast or broadcast).
fn is_one_host(ip: IpAddr) -> bool {
    let ip = match ip {
        IpAddr::V6(v6) => v6.to_ipv4_mapped().map_or(ip, IpAddr::V4),
        _ => ip,
    };
    !(ip.is_unspecified() || ip.is_multicast() || matches!(ip, IpAddr::V4(v4) if v4.is_broadcast()))
}

/// Syntax only, nothing is looked up. The input is never repeated in the error:
/// it may hold control characters or something private pasted by mistake.
fn parse_target(input: &str) -> Result<Target<'_>, String> {
    let bad = || "the TARGET must be HOST[:PORT] for one PC (port 1-65535)".to_string();
    if input.chars().any(char::is_control) {
        return Err(bad());
    }
    let s = input.trim();
    let literal = s.parse::<SocketAddr>().ok().or_else(|| {
        let bare = s.strip_prefix('[').and_then(|r| r.strip_suffix(']'));
        let ip = match bare {
            Some(v6) => v6.parse::<Ipv6Addr>().ok().map(IpAddr::V6),
            None => s.parse().ok(),
        };
        ip.map(|ip| SocketAddr::new(ip, DEFAULT_PORT))
    });
    if let Some(a) = literal {
        return if a.port() != 0 && is_one_host(a.ip()) {
            Ok(Target::Literal(a))
        } else {
            Err(bad())
        };
    }
    // What is left: a name, or an IPv6 address with a named zone (`fe80::1%eth0`).
    let (host, port) = match s.strip_prefix('[') {
        Some(rest) => {
            let (host, tail) = rest.split_once(']').ok_or_else(bad)?;
            if !host.contains('%') {
                return Err(bad());
            }
            let port = match tail {
                "" => None,
                _ => Some(tail.strip_prefix(':').ok_or_else(bad)?),
            };
            (host, port)
        }
        None => match s.split_once(':') {
            Some((h, p)) if !p.contains(':') => (h, Some(p)),
            _ => (s, None),
        },
    };
    let port = match port {
        Some(p) => p.parse().ok().filter(|p| *p != 0).ok_or_else(bad)?,
        None => DEFAULT_PORT,
    };
    let word = |w: &str| {
        !w.is_empty()
            && w.chars()
                .all(|c| c.is_alphanumeric() || matches!(c, '-' | '.' | '_'))
    };
    let ok = match host.split_once('%') {
        Some((ip, zone)) => ip.parse::<Ipv6Addr>().is_ok() && word(zone),
        None => word(host),
    };
    if ok {
        Ok(Target::Lookup(host, port))
    } else {
        Err(bad())
    }
}

/// Checks the form of a TARGET without any lookup (a usage error if it fails).
pub fn check_target(input: &str) -> Result<(), String> {
    parse_target(input).map(|_| ())
}

/// `HOST[:PORT]`, an IPv4 or IPv6 literal, or a name. Without a port, `DEFAULT_PORT`.
/// A name is resolved with the system resolver (a DNS query for that name only).
/// IPv4 comes first when a name has both: the game and the responder listen on IPv4.
pub fn resolve(input: &str) -> Result<SocketAddr, String> {
    let (host, port) = match parse_target(input)? {
        Target::Literal(a) => return Ok(a),
        Target::Lookup(host, port) => (host, port),
    };
    let found: Vec<SocketAddr> = (host, port)
        .to_socket_addrs()
        .map_err(|e| format!("cannot resolve {host:?}: {e}"))?
        .filter(|a| is_one_host(a.ip()))
        .collect();
    found
        .iter()
        .find(|a| a.is_ipv4())
        .or(found.first())
        .copied()
        .ok_or_else(|| format!("{host:?} has no usable address"))
}

fn new_session() -> u32 {
    let nanos = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map_or(0, |d| d.subsec_nanos());
    nanos ^ std::process::id().rotate_left(16)
}

/// Send `cfg.count` probes and collect the answers. A connected UDP socket means
/// only datagrams from `target` are accepted. Probes without an answer inside
/// `cfg.timeout` count as lost; late answers are ignored. A network that cannot be
/// used is a result ("unavailable"), not a failure of the tool.
pub fn probe(target: SocketAddr, cfg: &ProbeConfig) -> ProbeResult {
    if target.port() == 0 || !is_one_host(target.ip()) {
        return ProbeResult::not_run(target.to_string(), "invalid target address".into());
    }
    run_probe(target, cfg)
        .unwrap_or_else(|e| ProbeResult::not_run(target.to_string(), e.to_string()))
}

fn run_probe(target: SocketAddr, cfg: &ProbeConfig) -> io::Result<ProbeResult> {
    let local: SocketAddr = if target.is_ipv4() {
        (std::net::Ipv4Addr::UNSPECIFIED, 0).into()
    } else {
        (Ipv6Addr::UNSPECIFIED, 0).into()
    };
    let socket = UdpSocket::bind(local)?;
    socket.connect(target)?;

    let session = new_session();
    let count = cfg.count as usize;
    let mut sent_at: Vec<Option<Instant>> = vec![None; count];
    let mut rtts: Vec<Option<Duration>> = vec![None; count];
    let mut received = 0usize;
    let mut unreachable = false;
    let mut network_error = None;
    let mut end: Option<Instant> = None;
    let mut next = 0usize;
    let mut buf = vec![0u8; BUFFER_LEN];
    let start = Instant::now();

    loop {
        let now = Instant::now();
        if next < count && now >= start + cfg.interval * next as u32 {
            let packet = encode(KIND_PROBE, session, next as u32);
            match socket.send(&packet) {
                Ok(_) => sent_at[next] = Some(Instant::now()),
                Err(e) if is_icmp_error(&e) => unreachable = true,
                Err(e) => network_error = Some(e.to_string()),
            }
            next += 1;
            if next == count {
                end = Some(Instant::now() + cfg.timeout);
            }
            continue;
        }
        if let Some(end) = end
            && (now >= end || received == count)
        {
            break;
        }
        let wake = match end {
            Some(end) if next >= count => end,
            _ => start + cfg.interval * next as u32,
        };
        let wait = wake
            .saturating_duration_since(now)
            .max(Duration::from_millis(1));
        socket.set_read_timeout(Some(wait))?;
        match socket.recv(&mut buf) {
            Ok(n) => {
                let at = Instant::now();
                if let Some(h) = decode(&buf[..n])
                    && h.kind == KIND_REPLY
                    && h.session == session
                {
                    let i = h.seq as usize;
                    if i < count
                        && rtts[i].is_none()
                        && let Some(t0) = sent_at[i]
                    {
                        let rtt = at.duration_since(t0);
                        if rtt <= cfg.timeout {
                            rtts[i] = Some(rtt);
                            received += 1;
                        }
                    }
                }
            }
            Err(e) if is_timeout(&e) => {}
            Err(e) if is_icmp_error(&e) => unreachable = true,
            Err(e) => {
                network_error = Some(e.to_string());
                std::thread::sleep(Duration::from_millis(1));
            }
        }
    }

    let rtts = only_sent(&sent_at, rtts);
    let stats = summarize(&rtts);
    let verdict = classify_completed(&stats, cfg.count);
    if stats.sent < cfg.count {
        let detail = format!(
            "{} of {} planned probes could be sent",
            stats.sent, cfg.count
        );
        network_error = Some(match network_error {
            Some(e) => format!("{detail}: {e}"),
            None => detail,
        });
    }
    Ok(ProbeResult {
        target: target.to_string(),
        samples: rtts,
        stats,
        verdict,
        port_unreachable_seen: unreachable,
        network_error,
        elapsed: start.elapsed(),
    })
}

// A partially executed check cannot establish a stable connection.
fn classify_completed(stats: &Stats, requested: u32) -> Verdict {
    match classify(stats) {
        Verdict::Stable if stats.sent < requested => Verdict::Variable,
        verdict => verdict,
    }
}

/// A probe that never left this PC is not a lost packet.
fn only_sent(sent_at: &[Option<Instant>], rtts: Vec<Option<Duration>>) -> Vec<Option<Duration>> {
    sent_at
        .iter()
        .zip(rtts)
        .filter_map(|(sent, rtt)| sent.map(|_| rtt))
        .collect()
}

// ----------------------------------------------------------------- the responder

#[derive(Debug, Default, Clone, PartialEq, Eq)]
pub struct EchoStats {
    pub replied: u64,
    pub ignored_invalid: u64,
    pub ignored_rate_limited: u64,
}

/// Answer valid probes on `socket` until `stop` is set. Nothing about the senders
/// is stored or printed. Anything that is not exactly a valid probe is ignored
/// without an answer, and answers are capped at `max_per_sec` in total.
pub fn serve(socket: &UdpSocket, stop: &AtomicBool, max_per_sec: u32) -> io::Result<EchoStats> {
    socket.set_read_timeout(Some(Duration::from_millis(100)))?;
    let mut stats = EchoStats::default();
    let mut buf = vec![0u8; BUFFER_LEN];
    let mut errors_in_a_row = 0;
    let mut window = Instant::now();
    let mut in_window = 0u32;
    while !stop.load(Ordering::Relaxed) {
        let (n, from) = match socket.recv_from(&mut buf) {
            Ok(v) => v,
            Err(e) if is_timeout(&e) || is_icmp_error(&e) => continue,
            Err(e) => {
                errors_in_a_row += 1;
                if errors_in_a_row >= MAX_ERRORS_IN_A_ROW {
                    return Err(e);
                }
                std::thread::sleep(Duration::from_millis(50));
                continue;
            }
        };
        errors_in_a_row = 0;
        let header = match decode(&buf[..n]) {
            Some(h) if h.kind == KIND_PROBE => h,
            _ => {
                stats.ignored_invalid += 1;
                continue;
            }
        };
        if window.elapsed() >= Duration::from_secs(1) {
            window = Instant::now();
            in_window = 0;
        }
        if in_window >= max_per_sec {
            stats.ignored_rate_limited += 1;
            continue;
        }
        in_window += 1;
        // A failed send (unroutable or spoofed source) must not stop the responder.
        if socket
            .send_to(&encode(KIND_REPLY, header.session, header.seq), from)
            .is_ok()
        {
            stats.replied += 1;
        }
    }
    Ok(stats)
}

// ---------------------------------------------------------------------- output

fn opt(v: Option<f64>) -> String {
    v.map_or("null".to_string(), |x| format!("{x:.1}"))
}

fn json_string(s: &str) -> String {
    let mut out = String::from("\"");
    for c in s.chars() {
        match c {
            '"' | '\\' => out.extend(['\\', c]),
            c if c.is_control() => out.push_str(&format!("\\u{:04x}", c as u32)),
            c => out.push(c),
        }
    }
    out.push('"');
    out
}

pub fn to_json(r: &ProbeResult) -> String {
    let reasons: Vec<String> = reasons(&r.stats).iter().map(|s| json_string(s)).collect();
    // Nothing sent: no loss was measured, so none is reported.
    let loss = (r.stats.sent > 0).then_some(r.stats.loss_percent);
    format!(
        "{{\n  \"target\": {},\n  \"verdict\": \"{}\",\n  \"sent\": {},\n  \"received\": {},\n  \"loss_percent\": {},\n  \"rtt_min_ms\": {},\n  \"rtt_avg_ms\": {},\n  \"rtt_max_ms\": {},\n  \"jitter_ms\": {},\n  \"duration_ms\": {},\n  \"port_unreachable_seen\": {},\n  \"network_error\": {},\n  \"reasons\": [{}]\n}}\n",
        json_string(&r.target),
        r.verdict.as_str(),
        r.stats.sent,
        r.stats.received,
        opt(loss),
        opt(r.stats.rtt_min_ms),
        opt(r.stats.rtt_avg_ms),
        opt(r.stats.rtt_max_ms),
        opt(r.stats.jitter_ms),
        r.elapsed.as_millis(),
        r.port_unreachable_seen,
        r.network_error
            .as_deref()
            .map_or("null".to_string(), json_string),
        reasons.join(", ")
    )
}

fn report_text(value: &str) -> String {
    let mut out = String::new();
    for c in value.chars() {
        if c.is_control() {
            out.extend(c.escape_default());
        } else {
            out.push(c);
        }
    }
    out
}

pub fn format_report(r: &ProbeResult) -> String {
    let s = &r.stats;
    let mut out = format!(
        "Connection check to {} (diagnostic responder)\n",
        report_text(&r.target)
    );
    let ms = |v: Option<f64>| v.map_or("n/a".to_string(), |x| format!("{x:.1} ms"));
    if r.verdict == Verdict::Unavailable {
        out.push_str("Result: test unavailable (no answer)\n");
        if let Some(e) = &r.network_error {
            out.push_str(&format!(
                "  The network could not be used: {}\n",
                report_text(e)
            ));
        }
        if r.port_unreachable_seen {
            out.push_str("  The network reported that nothing is listening on that UDP port.\n");
        }
        out.push_str(
            "  Possible causes: the responder is not running, a firewall or NAT blocks UDP,\n  the address or port is wrong, or this PC or the host is offline.\n  This does not prove that the game host is unreachable, and it never blocks you from joining.\n",
        );
    } else {
        out.push_str(&format!("Result: {}\n", r.verdict.as_str()));
        out.push_str(&format!(
            "  Probes: {} sent, {} answered, {:.1}% lost\n  Round trip: min {}, avg {}, max {}\n  Jitter: {} (mean change between consecutive answers)\n  Measured over {:.1} s, just now.\n",
            s.sent,
            s.received,
            s.loss_percent,
            ms(s.rtt_min_ms),
            ms(s.rtt_avg_ms),
            ms(s.rtt_max_ms),
            ms(s.jitter_ms),
            r.elapsed.as_secs_f64()
        ));
        if let Some(e) = &r.network_error {
            out.push_str(&format!(
                "  Network errors during the check: {}\n",
                report_text(e)
            ));
        }
        for reason in reasons(s) {
            out.push_str(&format!("  - {reason}\n"));
        }
    }
    out.push_str(
        "Notes:\n  - Observed values only; nothing is estimated.\n  - This measures the path to the diagnostic responder, not the game. Real quality depends on the host, its network, the route and the other players.\n  - Thresholds are provisional and not yet validated on real networks.\n  - Nothing is stored or sent anywhere else. The address is used only for this test.\n",
    );
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::Arc;
    use std::thread::{self, JoinHandle};

    fn ms(v: u64) -> Option<Duration> {
        Some(Duration::from_millis(v))
    }

    fn near(a: Option<f64>, b: f64) -> bool {
        a.is_some_and(|a| (a - b).abs() < 1e-6)
    }

    fn spawn_echo(max_per_sec: u32) -> (SocketAddr, Arc<AtomicBool>, JoinHandle<EchoStats>) {
        let socket = UdpSocket::bind("127.0.0.1:0").unwrap();
        let addr = socket.local_addr().unwrap();
        let stop = Arc::new(AtomicBool::new(false));
        let flag = Arc::clone(&stop);
        let handle = thread::spawn(move || serve(&socket, &flag, max_per_sec).unwrap());
        (addr, stop, handle)
    }

    fn finish(stop: Arc<AtomicBool>, handle: JoinHandle<EchoStats>) -> EchoStats {
        stop.store(true, Ordering::Relaxed);
        handle.join().unwrap()
    }

    fn stats_of(rtts: &[u64]) -> Stats {
        let samples: Vec<_> = rtts.iter().map(|&v| ms(v)).collect();
        summarize(&samples)
    }

    #[test]
    fn summarize_counts_loss_and_jitter() {
        let s = summarize(&[ms(10), ms(12), None, ms(20)]);
        assert_eq!((s.sent, s.received), (4, 3));
        assert!((s.loss_percent - 25.0).abs() < 1e-9);
        assert!(near(s.rtt_min_ms, 10.0) && near(s.rtt_max_ms, 20.0));
        assert!(near(s.rtt_avg_ms, 14.0));
        assert!(near(s.jitter_ms, 5.0), "{:?}", s.jitter_ms);
    }

    #[test]
    fn no_answer_is_unavailable_not_a_score() {
        let s = summarize(&[None, None, None, None, None]);
        assert_eq!(s.received, 0);
        assert!(s.rtt_avg_ms.is_none() && s.jitter_ms.is_none());
        assert_eq!(classify(&s), Verdict::Unavailable);
        assert!(reasons(&s).is_empty());
    }

    #[test]
    fn thresholds_classify_as_documented() {
        assert_eq!(classify(&stats_of(&[20; 20])), Verdict::Stable);
        // jitter 30 ms: above stable (15), not above degraded (40)
        let alt30: Vec<u64> = (0..20).map(|i| if i % 2 == 0 { 20 } else { 50 }).collect();
        assert_eq!(classify(&stats_of(&alt30)), Verdict::Variable);
        // jitter 60 ms
        let alt60: Vec<u64> = (0..20).map(|i| if i % 2 == 0 { 20 } else { 80 }).collect();
        assert_eq!(classify(&stats_of(&alt60)), Verdict::Degraded);
        // a single spike: jitter stays low but the spread exceeds 100 ms
        let mut spike = vec![20u64; 20];
        spike[10] = 125;
        let s = stats_of(&spike);
        assert!(s.jitter_ms.unwrap() <= STABLE_MAX_JITTER_MS);
        assert_eq!(classify(&s), Verdict::Variable);
        assert!(reasons(&s).iter().any(|r| r.contains("spikes")));
    }

    #[test]
    fn loss_thresholds() {
        let with_lost = |lost: usize| {
            let mut v: Vec<Option<Duration>> = vec![ms(20); 20];
            v.iter_mut().take(lost).for_each(|x| *x = None);
            summarize(&v)
        };
        assert_eq!(classify(&with_lost(0)), Verdict::Stable);
        assert_eq!(classify(&with_lost(1)), Verdict::Variable); // 5%: not above 5
        assert_eq!(classify(&with_lost(2)), Verdict::Degraded); // 10%
    }

    #[test]
    fn a_single_answer_is_never_called_stable() {
        let s = summarize(&[ms(20), None, None, None, None]);
        assert_ne!(classify(&s), Verdict::Stable);
    }

    #[test]
    fn config_limits_keep_the_check_light() {
        assert!(ProbeConfig::new(20, 100, 1000).is_ok());
        assert!(ProbeConfig::new(4, 100, 1000).is_err());
        assert!(ProbeConfig::new(51, 100, 1000).is_err());
        assert!(ProbeConfig::new(20, 49, 1000).is_err());
        assert!(ProbeConfig::new(20, 100, 99).is_err());
        assert!(ProbeConfig::new(20, 100, 5001).is_err());
        assert_eq!(ProbeConfig::default().count(), DEFAULT_COUNT);
    }

    #[test]
    fn resolve_accepts_literals_with_and_without_port() {
        assert_eq!(resolve("127.0.0.1:9000").unwrap().port(), 9000);
        assert_eq!(resolve("127.0.0.1").unwrap().port(), DEFAULT_PORT);
        assert_eq!(resolve("::1").unwrap().port(), DEFAULT_PORT);
        assert_eq!(resolve("[::1]:9000").unwrap().port(), 9000);
        assert!(resolve("").is_err());
        assert!(resolve("   ").is_err());
    }

    #[test]
    fn loopback_probe_gets_every_answer() {
        let (addr, stop, handle) = spawn_echo(MAX_REPLIES_PER_SEC);
        let cfg = ProbeConfig::new(10, 50, 500).unwrap();
        let r = probe(addr, &cfg);
        let echo = finish(stop, handle);
        assert_eq!((r.stats.sent, r.stats.received), (10, 10));
        assert_eq!(r.stats.loss_percent, 0.0);
        assert_ne!(r.verdict, Verdict::Unavailable);
        assert_eq!(echo.replied, 10);
        assert_eq!(echo.ignored_invalid, 0);
    }

    #[test]
    fn nothing_listening_is_unavailable() {
        let port = {
            let s = UdpSocket::bind("127.0.0.1:0").unwrap();
            s.local_addr().unwrap().port()
        };
        let cfg = ProbeConfig::new(5, 50, 200).unwrap();
        let r = probe(([127, 0, 0, 1], port).into(), &cfg);
        assert_eq!(r.stats.received, 0);
        assert_eq!(r.verdict, Verdict::Unavailable);
        assert!(format_report(&r).contains("test unavailable"));
    }

    #[test]
    fn lost_probes_are_counted_as_loss() {
        // A responder that silently drops every 4th probe (seq 3, 7, 11).
        let socket = UdpSocket::bind("127.0.0.1:0").unwrap();
        let addr = socket.local_addr().unwrap();
        socket
            .set_read_timeout(Some(Duration::from_millis(100)))
            .unwrap();
        let stop = Arc::new(AtomicBool::new(false));
        let flag = Arc::clone(&stop);
        let handle = thread::spawn(move || {
            let mut buf = [0u8; 64];
            while !flag.load(Ordering::Relaxed) {
                if let Ok((n, from)) = socket.recv_from(&mut buf)
                    && let Some(h) = decode(&buf[..n])
                    && h.seq % 4 != 3
                {
                    socket
                        .send_to(&encode(KIND_REPLY, h.session, h.seq), from)
                        .unwrap();
                }
            }
        });
        let r = probe(addr, &ProbeConfig::new(12, 50, 300).unwrap());
        stop.store(true, Ordering::Relaxed);
        handle.join().unwrap();
        assert_eq!((r.stats.sent, r.stats.received), (12, 9));
        assert!((r.stats.loss_percent - 25.0).abs() < 1e-9);
        assert_eq!(r.verdict, Verdict::Degraded);
        assert!(r.samples[3].is_none() && r.samples[7].is_none() && r.samples[11].is_none());
    }

    #[test]
    fn responder_ignores_anything_but_a_valid_probe_and_never_amplifies() {
        let (addr, stop, handle) = spawn_echo(MAX_REPLIES_PER_SEC);
        let client = UdpSocket::bind("127.0.0.1:0").unwrap();
        client
            .set_read_timeout(Some(Duration::from_millis(300)))
            .unwrap();
        let mut bad_magic = encode(KIND_PROBE, 1, 1);
        bad_magic[0] = b'X';
        let garbage: [Vec<u8>; 4] = [
            vec![0u8; PACKET_LEN - 1],
            vec![0u8; PACKET_LEN + 1],
            bad_magic.to_vec(),
            encode(KIND_REPLY, 1, 1).to_vec(), // a reply is not a probe
        ];
        let mut buf = [0u8; 2048];
        for g in &garbage {
            client.send_to(g, addr).unwrap();
        }
        assert!(
            client.recv_from(&mut buf).is_err(),
            "invalid packets must get no answer"
        );
        let probe_packet = encode(KIND_PROBE, 0xABCD, 7);
        client.send_to(&probe_packet, addr).unwrap();
        let (n, _) = client.recv_from(&mut buf).unwrap();
        assert_eq!(
            n,
            probe_packet.len(),
            "reply must not be larger than the probe"
        );
        let h = decode(&buf[..n]).unwrap();
        assert_eq!((h.kind, h.session, h.seq), (KIND_REPLY, 0xABCD, 7));
        let echo = finish(stop, handle);
        assert_eq!(echo.ignored_invalid, 4);
        assert_eq!(echo.replied, 1);
    }

    #[test]
    fn responder_caps_replies_per_second() {
        let (addr, stop, handle) = spawn_echo(5);
        let client = UdpSocket::bind("127.0.0.1:0").unwrap();
        client
            .set_read_timeout(Some(Duration::from_millis(300)))
            .unwrap();
        for seq in 0..20 {
            client.send_to(&encode(KIND_PROBE, 1, seq), addr).unwrap();
        }
        let mut buf = [0u8; 2048];
        let mut got = 0;
        while client.recv_from(&mut buf).is_ok() {
            got += 1;
        }
        let echo = finish(stop, handle);
        assert!((1..=10).contains(&got), "got {got}"); // 5, or 10 if a window boundary was crossed
        assert_eq!(echo.replied + echo.ignored_rate_limited, 20);
        assert!(echo.ignored_rate_limited >= 10);
    }

    #[test]
    fn report_states_what_it_does_not_measure() {
        let (addr, stop, handle) = spawn_echo(MAX_REPLIES_PER_SEC);
        let r = probe(addr, &ProbeConfig::new(5, 50, 300).unwrap());
        finish(stop, handle);
        let text = format_report(&r);
        assert!(text.contains("not the game"));
        assert!(text.contains("provisional"));
        let json = to_json(&r);
        assert!(json.contains("\"verdict\""));
        assert!(json.contains("\"sent\": 5"));
    }

    #[test]
    fn an_oversized_datagram_does_not_stop_the_responder() {
        let (addr, stop, handle) = spawn_echo(MAX_REPLIES_PER_SEC);
        let client = UdpSocket::bind("127.0.0.1:0").unwrap();
        // Kept under the system receive buffer (64 KiB): a full buffer drops probes too.
        for len in [2049, 9000, 20_000] {
            client.send_to(&vec![0u8; len], addr).unwrap();
        }
        let r = probe(addr, &ProbeConfig::new(5, 50, 300).unwrap());
        let echo = finish(stop, handle);
        assert_eq!(r.stats.received, 5);
        assert_eq!(echo.ignored_invalid, 3);
    }

    #[test]
    fn a_target_that_cannot_be_reached_is_unavailable_not_an_error() {
        // Windows refuses this address at once, as it does without a network: nothing is sent.
        let r = probe(
            ([0, 0, 0, 0], 9).into(),
            &ProbeConfig::new(5, 50, 100).unwrap(),
        );
        assert_eq!(r.verdict, Verdict::Unavailable);
        assert!(cfg!(not(windows)) || r.network_error.is_some(), "{r:?}");
        assert!(format_report(&r).contains("test unavailable"));
    }

    #[test]
    fn a_check_that_did_not_start_reports_no_loss() {
        let r = ProbeResult::not_run("a\"b\\c".into(), "no \"route\"\n".into());
        let json = to_json(&r);
        assert!(json.contains(r#""target": "a\"b\\c""#), "{json}");
        assert!(
            json.contains(r#""network_error": "no \"route\"\u000a""#),
            "{json}"
        );
        assert!(json.contains(r#""loss_percent": null"#), "{json}");
    }

    #[test]
    fn a_slow_but_steady_path_is_degraded_like_in_a_match() {
        assert_eq!(classify(&stats_of(&[190; 10])), Verdict::Stable);
        let slow = stats_of(&[250; 10]);
        assert_eq!(classify(&slow), Verdict::Degraded);
        assert!(reasons(&slow)[0].contains("250 ms"));
    }

    #[test]
    fn a_name_with_both_families_gives_ipv4() {
        assert!(resolve("localhost").unwrap().is_ipv4());
        assert!(resolve("[::1]:9000").unwrap().is_ipv6());
    }

    #[test]
    fn probes_that_never_left_are_not_counted_as_loss() {
        let t = Some(Instant::now());
        let samples = only_sent(&[t, None, t, None], vec![ms(10), None, None, None]);
        assert_eq!(samples, vec![ms(10), None]);
        assert!(near(Some(summarize(&samples).loss_percent), 50.0));
        assert_eq!(summarize(&only_sent(&[None; 5], vec![None; 5])).sent, 0);
        let stable = summarize(&[ms(10), ms(10)]);
        assert_eq!(classify_completed(&stable, 2), Verdict::Stable);
        assert_eq!(classify_completed(&stable, 5), Verdict::Variable);
        assert_eq!(classify_completed(&summarize(&[]), 5), Verdict::Unavailable);
    }

    #[test]
    fn control_characters_cannot_forge_text_report_lines() {
        let r = ProbeResult::not_run(
            "local\nResult: stable\u{1b}[2J".into(),
            "failed\r\nforged".into(),
        );
        let report = format_report(&r);
        assert!(
            !report
                .lines()
                .any(|line| line == "Result: stable" || line == "forged")
        );
        assert!(!report.contains('\u{1b}'));
        assert!(report.contains("test unavailable"));
    }

    #[test]
    fn malformed_targets_are_refused_before_any_lookup() {
        for bad in [
            "",
            "192.0.2.1:0",
            "192.0.2.1:99999",
            "host.invalid:abc",
            "http://u:secret@host.invalid/",
            "a\nResult: stable\u{1b}[2J",
            "0.0.0.0",
            "255.255.255.255",
            "224.0.0.1",
            "[ff02::1]:7778",
            "[::ffff:0.0.0.0]:7778",
            "[::ffff:224.0.0.1]:7778",
            "[::ffff:255.255.255.255]:7778",
            "localhost\n",
            "\tlocalhost",
        ] {
            let e = check_target(bad).unwrap_err();
            assert!(!e.contains("secret") && !e.contains('\u{1b}'), "{bad:?}");
        }
        for good in [
            "192.0.2.1",
            "192.0.2.1:9000",
            "::1",
            "[::1]",
            "[::1]:9000",
            "fe80::1%eth0",
            "[fe80::1%eth0]:9000",
            "my-host.invalid:9000",
        ] {
            assert!(check_target(good).is_ok(), "{good}");
        }
        assert_eq!(resolve("[::1]"), Ok("[::1]:7778".parse().unwrap()));
    }
}
