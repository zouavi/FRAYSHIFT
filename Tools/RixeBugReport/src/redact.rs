//! Hand-written log redaction (no regex). Each rule works on chars, never on bytes.

const SECRET_KEYS: [&str; 25] = [
    "authorization",
    // Longer names first: the first key that matches wins.
    "session_id",
    "sessionid",
    "joincode",
    "invitecode",
    "passphrase",
    "password",
    "passwd",
    "api_key",
    "apikey",
    "session",
    "secret",
    "token",
    "auth",
    "code",
    "pwd",
    "rixekey",
    "rixeseat",
    "rixe2",
    // Unreal prints these identifiers itself; they can hold the PC name of a player.
    "uniqueid",
    "loginid",
    "userid",
    "epicaccountid",
    "epicuserid",
    "epicusername",
];

/// Keys also recognised inside a camelCase name ("accessToken"). `code`, `session` and `auth`
/// are left out: "ErrorCode: 3" and "LogGameSession: Warning" are useful diagnostics.
const CAMEL_KEYS: [&str; 6] = ["password", "passwd", "apikey", "secret", "token", "pwd"];

/// Lines where Unreal writes a PC, account or player name up to the end of the line.
const IDENTITY_MARKERS: [&str; 5] = [
    "loginit: computer:",
    "loginit: user:",
    "loginit: display: computer:",
    "loginit: display: user:",
    "join succeeded:",
];

/// Keeps the last `keep` newline-terminated records, drops private lines, redacts the rest.
/// An unfinished trailing record may have been cut through an identifier, path, or email.
pub fn redact_logs(text: &str, keep: usize) -> String {
    // NUL bytes (UTF-16 without a mark, file damaged by a crash) would hide words from every rule.
    let text = text.replace('\0', "");
    let Some(end) = text.rfind('\n') else {
        return String::new();
    };
    let lines: Vec<&str> = text[..=end].lines().collect();
    let start = lines.len().saturating_sub(keep);
    let mut out = String::new();
    for line in lines[start..].iter().filter(|l| !is_private_line(l)) {
        out.push_str(&redact_line(line));
        out.push('\n');
    }
    out
}

/// Chat and voice lines are never kept. The game has no dedicated chat log category,
/// so any line mentioning "chat" (for example `rixe.test.chat`, `[Chat]`) or "voice" goes.
pub fn is_private_line(line: &str) -> bool {
    let lower = line.to_lowercase();
    lower.contains("voice")
        || lower.contains("chat")
        || lower.contains("logrixelocalmusic:")
        || lower.contains("logrixeaudiocheck:")
        || has_media_filename(&lower)
}

// Local-media names can themselves expose private information. Do not retain a
// filename even when a path was already partly redacted; the caller can emit a
// separate path-free diagnostic code. Match whole extension tokens, not ".wavetable".
fn has_media_filename(lower: &str) -> bool {
    [
        ".wav", ".mp3", ".flac", ".ogg", ".opus", ".m4a", ".aac", ".wma", ".aiff", ".aif",
    ]
    .iter()
    .any(|ext| {
        lower.match_indices(ext).any(|(start, _)| {
            lower[start + ext.len()..]
                .chars()
                .next()
                .is_none_or(|c| !c.is_alphanumeric() && c != '_')
        })
    })
}

pub fn redact_line(line: &str) -> String {
    let s = redact_identities(line);
    let s = redact_url_credentials(&s);
    let s = redact_secrets(&s);
    let s = redact_paths(&s);
    let s = redact_emails(&s);
    let s = redact_ipv6(&s);
    redact_ipv4(&s)
}

/// Names written by the engine: PC and account at startup, players joining, `?Name=` options.
fn redact_identities(line: &str) -> String {
    // ASCII lowercase keeps every byte offset.
    let lower = line.to_ascii_lowercase();
    for marker in IDENTITY_MARKERS {
        if let Some(at) = lower.find(marker) {
            let end = at + marker.len();
            if !line[end..].trim().is_empty() {
                return format!("{} <user>", &line[..end]);
            }
        }
    }
    let mut out = String::new();
    let mut last = 0;
    while let Some(found) = lower[last..].find("?name=") {
        let start = last + found + "?name=".len();
        let tail = &lower[start..];
        // A name may hold spaces, '&' and quotes: on a LogNet line only the next '?' option or
        // "userId:" ends it. Elsewhere '&' and '"' still close it.
        let user_id = tail.find(" userid:");
        let stop = match user_id {
            Some(_) => tail.find('?'),
            None => tail.find(['?', '&', '"']),
        };
        let length = [stop, user_id]
            .into_iter()
            .flatten()
            .min()
            .unwrap_or(tail.len());
        out.push_str(&line[last..start]);
        if length > 0 {
            out.push_str("<user>");
        }
        last = start + length;
    }
    out.push_str(&line[last..]);
    out
}

/// `scheme://name:password@host` keeps only the scheme and the host.
fn redact_url_credentials(s: &str) -> String {
    let mut out = String::new();
    let mut rest = s;
    while let Some(at) = rest.find("://") {
        let (head, tail) = rest.split_at(at + 3);
        out.push_str(head);
        let end = tail
            .find(|ch: char| {
                ch.is_whitespace() || matches!(ch, '/' | '\\' | '?' | '#' | '"' | '\'' | '<' | '>')
            })
            .unwrap_or(tail.len());
        rest = match tail[..end].rfind('@') {
            Some(p) if p > 0 => {
                out.push_str("<redacted>");
                &tail[p..]
            }
            _ => tail,
        };
    }
    out.push_str(rest);
    out
}

fn word_char(c: char) -> bool {
    c.is_alphanumeric() || c == '_'
}

fn is_sep(c: char) -> bool {
    c == '/' || c == '\\'
}

fn is_value_end(c: char) -> bool {
    c.is_whitespace() || matches!(c, ',' | ';' | '&' | '"' | '\'' | ')' | ']' | '}')
}

pub fn redact_secrets(s: &str) -> String {
    let c: Vec<char> = s.chars().collect();
    let lower: Vec<char> = c.iter().map(|x| x.to_ascii_lowercase()).collect();
    let mut out = String::new();
    let mut i = 0;
    while i < c.len() {
        if (i == 0 || !c[i - 1].is_ascii_alphanumeric())
            && let Some(end) = invite_end(&lower, i)
        {
            out.push_str("<redacted>");
            i = end;
            continue;
        }
        let boundary = i == 0 || !c[i - 1].is_ascii_alphanumeric();
        let camel = i > 0 && c[i - 1].is_ascii_lowercase() && c[i].is_ascii_uppercase();
        if (boundary || camel)
            && let Some((key_end, key)) = match_key(&lower, i)
            && (boundary || CAMEL_KEYS.contains(&key))
            && let Some((value_start, value_end)) = value_span(&c, key_end, key)
        {
            out.extend(&c[i..value_start]);
            out.push_str("<redacted>");
            i = value_end;
            continue;
        }
        out.push(c[i]);
        i += 1;
    }
    out
}

// The displayed invite has eight groups of five base32 characters, not a RIXE issue or report ID.
fn invite_end(lower: &[char], start: usize) -> Option<usize> {
    if !lower[start..].starts_with(&['r', 'i', 'x', 'e']) {
        return None;
    }
    let mut end = start + 4;
    let grouped = lower.get(end) == Some(&'-');
    for _ in 0..8 {
        if grouped {
            if lower.get(end) != Some(&'-') {
                return None;
            }
            end += 1;
        }
        let group = lower.get(end..end + 5)?;
        if !group
            .iter()
            .all(|c| "abcdefghjklmnpqrstuvwxyz23456789".contains(*c))
        {
            return None;
        }
        end += 5;
    }
    (!lower.get(end).is_some_and(|c| word_char(*c))).then_some(end)
}

fn match_key(lower: &[char], i: usize) -> Option<(usize, &'static str)> {
    SECRET_KEYS.iter().find_map(|key| {
        let n = key.chars().count();
        let end = i + n;
        (end <= lower.len() && lower[i..end].iter().copied().eq(key.chars())).then_some((end, *key))
    })
}

/// `\"` as found in JSON that was itself logged inside a JSON string.
fn is_escaped_quote(c: &[char], i: usize) -> bool {
    c.get(i) == Some(&'\\') && matches!(c.get(i + 1), Some('"' | '\''))
}

/// Value between two escaped quotes; a quote behind several backslashes belongs to the value.
fn escaped_span(c: &[char], start: usize, quote: char) -> Option<(usize, usize)> {
    let mut end = start;
    while end < c.len() {
        let slashes = c[end..].iter().take_while(|ch| **ch == '\\').count();
        if slashes <= 1 && c.get(end + slashes) == Some(&quote) {
            break;
        }
        end += slashes + 1;
    }
    let end = end.min(c.len());
    let value: String = c[start..end].iter().collect();
    (end > start && value != "<redacted>").then_some((start, end))
}

fn value_span(c: &[char], key_end: usize, key: &str) -> Option<(usize, usize)> {
    // Unreal separates successive travel options with '?' rather than '&'.
    let unreal_option = matches!(key, "rixekey" | "rixeseat");
    let end_value = |ch| is_value_end(ch) || (unreal_option && ch == '?');
    let mut j = key_end;
    if is_escaped_quote(c, j) {
        j += 1;
    }
    if j < c.len() && (c[j] == '"' || c[j] == '\'') {
        j += 1;
    }
    while j < c.len() && (c[j] == ' ' || c[j] == '\t') {
        j += 1;
    }
    if j >= c.len() || (c[j] != '=' && c[j] != ':') {
        return None;
    }
    j += 1;
    while j < c.len() && (c[j] == ' ' || c[j] == '\t') {
        j += 1;
    }
    if is_escaped_quote(c, j) {
        return escaped_span(c, j + 2, c[j + 1]);
    }
    if let Some(quote @ ('"' | '\'')) = c.get(j).copied() {
        let start = j + 1;
        let mut end = start;
        while end < c.len() && c[end] != quote {
            // Escaped quotes inside a quoted value do not close it.
            end += if c[end] == '\\' && end + 1 < c.len() {
                2
            } else {
                1
            };
        }
        let value: String = c[start..end].iter().collect();
        return (end > start && value != "<redacted>").then_some((start, end));
    }
    let start = j;
    // The header value is "<scheme> <credentials>", whatever the scheme: take all of it.
    let whole = key == "authorization";
    let stops = |ch: char| {
        if whole {
            matches!(ch, '"' | '\'')
        } else {
            end_value(ch)
        }
    };
    while j < c.len() && !stops(c[j]) {
        j += 1;
    }
    if j == start {
        return None;
    }
    let value: String = c[start..j].iter().collect();
    if value == "<redacted>" {
        return None;
    }
    let scheme = value.to_ascii_lowercase();
    if scheme == "bearer" || scheme == "basic" {
        let mut k = j;
        while k < c.len() && (c[k] == ' ' || c[k] == '\t') {
            k += 1;
        }
        let token_start = k;
        while k < c.len() && !end_value(c[k]) {
            k += 1;
        }
        if k > token_start {
            j = k;
        }
    }
    Some((start, j))
}

/// `C:\Users\<name>\...`, `/home/<name>/...`, `/Users/<name>/...` become `<user>`.
pub fn redact_paths(s: &str) -> String {
    let c: Vec<char> = s.chars().collect();
    let lower: Vec<char> = c.iter().map(|x| x.to_ascii_lowercase()).collect();
    let n = c.len();
    let mut out = String::new();
    let mut i = 0;
    while i < n {
        // "/Game/Users/Map" is an asset, but "../../../Users/name" is a profile path as Unreal
        // prints it, and "\\nas\Users\name" is a shared one.
        let starts_path = i == 0
            || c[i] == '\\'
            || !(word_char(c[i - 1]) || c[i - 1] == '.')
            || (i > 1 && c[i - 1] == '.' && c[i - 2] == '.');
        if is_sep(c[i]) && starts_path {
            let marker = ["users", "home"].iter().find(|m| {
                let len = m.chars().count();
                i + 1 + len < n
                    && lower[i + 1..i + 1 + len].iter().copied().eq(m.chars())
                    && is_sep(c[i + 1 + len])
            });
            if let Some(m) = marker {
                let mut start = i + 2 + m.len();
                // Escaped or doubled separators: `C:\\Users\\name`.
                while start < n && is_sep(c[start]) {
                    start += 1;
                }
                let end = if c[i] == '\\' || *m == "users" {
                    windows_name_end(&c, start)
                } else {
                    unix_name_end(&c, start)
                };
                let name: String = c[start..end].iter().collect();
                if !name.is_empty() && name != "<user>" {
                    out.extend(&c[i..start]);
                    out.push_str("<user>");
                    i = end;
                    continue;
                }
            }
        }
        out.push(c[i]);
        i += 1;
    }
    out
}

/// Windows names may contain spaces and apostrophes, with `\` as with `/`: take everything up to
/// the next separator. Without one, nothing marks the end of the name: the rest of the line goes
/// too, up to a character that closes the path.
fn windows_name_end(c: &[char], start: usize) -> usize {
    let forbidden = |ch: char| matches!(ch, '"' | '<' | '>' | '|' | '*' | '?' | ':');
    let end = (start..c.len())
        .find(|&j| is_sep(c[j]) || forbidden(c[j]))
        .unwrap_or(c.len());
    if end < c.len() && is_sep(c[end]) {
        return end;
    }
    let letter = |j: usize| c.get(j).is_some_and(|ch| ch.is_alphanumeric());
    let closes = |j: usize| match c[j] {
        ',' | ';' | '=' | ')' | ']' => true,
        '\'' => !(j > start && letter(j - 1) && letter(j + 1)),
        _ => false,
    };
    (start..end).find(|&j| closes(j)).unwrap_or(end)
}

fn unix_name_end(c: &[char], start: usize) -> usize {
    (start..c.len())
        .find(|&j| {
            let inner = c[j] == '\''
                && j > start
                && c[j - 1].is_alphanumeric()
                && c.get(j + 1).is_some_and(|ch| ch.is_alphanumeric());
            is_sep(c[j]) || c[j].is_whitespace() || c[j] == '"' || (c[j] == '\'' && !inner)
        })
        .unwrap_or(c.len())
}

pub fn redact_emails(s: &str) -> String {
    let c: Vec<char> = s.chars().collect();
    // Accented letters are valid on both sides; U+FFFD stands for one read from a Latin-1 log.
    // U+0300..U+036F are the accents of decomposed (NFD) text.
    let local = |ch: char| {
        ch.is_alphanumeric()
            || matches!(
                ch,
                '.' | '_' | '%' | '+' | '-' | '!' | '#' | '=' | '\u{FFFD}' | '\u{300}'..='\u{36F}'
            )
    };
    let domain = |ch: char| ch.is_alphanumeric() || ch == '.' || ch == '-';
    let mut out = String::new();
    let mut last = 0;
    for i in 0..c.len() {
        if i < last {
            continue;
        }
        let at_len = if c[i] == '@' {
            1
        } else if c.get(i..i + 3) == Some(&['%', '4', '0']) {
            3
        } else {
            continue;
        };
        let mut l = i;
        // An apostrophe belongs to the address only between two letters or digits, so that
        // the quotes around 'bob@example.com' are kept.
        let apostrophe = |k: usize| {
            matches!(c[k], '\'' | '’')
                && k > last
                && c[k - 1].is_alphanumeric()
                && c[k + 1].is_alphanumeric()
        };
        while l > last && (local(c[l - 1]) || apostrophe(l - 1)) {
            l -= 1;
        }
        let mut r = i + at_len;
        while r < c.len() && domain(c[r]) {
            r += 1;
        }
        while r > i + at_len && matches!(c[r - 1], '.' | '-') {
            r -= 1;
        }
        let host: String = c[i + at_len..r].iter().collect();
        let labels: Vec<&str> = host.split('.').collect();
        let tld_ok = labels.last().is_some_and(|t| {
            // "xn--..." is an internationalised top-level domain.
            t.len() >= 2 && (t.chars().all(char::is_alphabetic) || t.starts_with("xn--"))
        });
        let numeric_host = host.parse::<std::net::Ipv4Addr>().is_ok();
        if l < i
            && labels.len() >= 2
            && labels.iter().all(|x| !x.is_empty())
            && (tld_ok || numeric_host)
        {
            out.extend(&c[last..l]);
            out.push_str("<email>");
            last = r;
        }
    }
    out.extend(&c[last..]);
    out
}

pub fn redact_ipv4(s: &str) -> String {
    let c: Vec<char> = s.chars().collect();
    let n = c.len();
    let mut out = String::new();
    let mut i = 0;
    while i < n {
        if !c[i].is_ascii_digit() {
            out.push(c[i]);
            i += 1;
            continue;
        }
        let mut j = i;
        while j < n && (c[j].is_ascii_digit() || c[j] == '.') {
            j += 1;
        }
        let mut e = j;
        while e > i && c[e - 1] == '.' {
            e -= 1;
        }
        let before_ok = i == 0 || !c[i - 1].is_alphanumeric();
        let after_ok = j >= n || !c[j].is_alphanumeric();
        let text: String = c[i..e].iter().collect();
        if before_ok && after_ok && is_ipv4(&text) {
            out.push_str("<ip>");
            out.extend(&c[e..j]);
        } else {
            out.extend(&c[i..j]);
        }
        i = j;
    }
    out
}

fn is_ipv4(text: &str) -> bool {
    let parts: Vec<&str> = text.split('.').collect();
    parts.len() == 4
        && parts.iter().all(|p| {
            (1..=3).contains(&p.len())
                && p.chars().all(|ch| ch.is_ascii_digit())
                && p.parse::<u16>().is_ok_and(|v| v <= 255)
        })
}

pub fn redact_ipv6(s: &str) -> String {
    let c: Vec<char> = s.chars().collect();
    let n = c.len();
    let mut out = String::new();
    let mut i = 0;
    while i < n {
        if !(c[i].is_ascii_hexdigit() || c[i] == ':') {
            out.push(c[i]);
            i += 1;
            continue;
        }
        let mut j = i;
        while j < n && (c[j].is_ascii_hexdigit() || c[j] == ':') {
            j += 1;
        }
        let before_ok = i == 0 || !c[i - 1].is_alphanumeric();
        if !before_ok
            && let Some(p) = (i..j).find(|&k| c[k] == ':')
            && p + 1 < j
            && c[p + 1] != ':'
        {
            // End of a label glued to the address ("Addr:fe80::1"): start again after its ':'.
            out.extend(&c[i..=p]);
            i = p + 1;
            continue;
        }
        if before_ok && let Some(end) = mapped_ipv4_end(&c, i, j) {
            out.push_str("<ip>");
            i = end;
            continue;
        }
        let mut e = j;
        if e - i >= 2 && c[e - 1] == ':' && c[e - 2] != ':' {
            e -= 1;
        }
        let after_ok = j >= n || !c[j].is_alphanumeric();
        let text: String = c[i..e].iter().collect();
        if before_ok && after_ok && is_ipv6(&text) {
            out.push_str("<ip>");
            out.extend(&c[e..j]);
        } else {
            out.extend(&c[i..j]);
        }
        i = j;
    }
    out
}

/// End of an address such as `::ffff:192.0.2.5`, whose hexadecimal run is `c[start..run_end]`.
fn mapped_ipv4_end(c: &[char], start: usize, run_end: usize) -> Option<usize> {
    if c.get(run_end) != Some(&'.') {
        return None;
    }
    let colon = (start..run_end).rfind(|&k| c[k] == ':')?;
    let mut end = colon + 1;
    while end < c.len() && (c[end].is_ascii_digit() || c[end] == '.') {
        end += 1;
    }
    if c.get(end).is_some_and(|ch| ch.is_alphanumeric()) {
        return None;
    }
    while c[end - 1] == '.' {
        end -= 1;
    }
    let prefix: String = c[start..=colon].iter().collect();
    let ipv4: String = c[colon + 1..end].iter().collect();
    // The dotted part stands for the last two groups.
    (is_ipv4(&ipv4) && is_ipv6(&format!("{prefix}0:0"))).then_some(end)
}

fn is_ipv6(text: &str) -> bool {
    if text.matches(':').count() < 2
        || text.contains(":::")
        || text.matches("::").count() > 1
        || !text.chars().any(|ch| ch.is_ascii_hexdigit())
    {
        return false;
    }
    let groups: Vec<&str> = text.split(':').filter(|g| !g.is_empty()).collect();
    if !groups
        .iter()
        .all(|g| g.len() <= 4 && g.chars().all(|ch| ch.is_ascii_hexdigit()))
    {
        return false;
    }
    if text.contains("::") {
        groups.len() <= 7
    } else {
        text.matches(':').count() == 7 && groups.len() == 8
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn emails_are_redacted() {
        assert_eq!(
            redact_line("mail bob.x+y@example.co.uk now"),
            "mail <email> now"
        );
        assert_eq!(redact_line("a@b.com, c@d.org."), "<email>, <email>.");
    }

    #[test]
    fn non_emails_are_kept() {
        assert_eq!(
            redact_line("at @home and user@host"),
            "at @home and user@host"
        );
        assert_eq!(redact_line("x@y.1"), "x@y.1");
    }

    #[test]
    fn ipv4_redacted_versions_kept() {
        assert_eq!(redact_line("peer 192.168.1.20:7777"), "peer <ip>:7777");
        assert_eq!(redact_line("ip=10.0.0.1."), "ip=<ip>.");
        assert_eq!(
            redact_line("UE 5.8.0 and 1.2.3.4.5"),
            "UE 5.8.0 and 1.2.3.4.5"
        );
        assert_eq!(
            redact_line("v1.2.3.4 256.1.1.1 1.2.3"),
            "v1.2.3.4 256.1.1.1 1.2.3"
        );
        assert_eq!(
            redact_line("[2026.12.18-12.30.45:123]"),
            "[2026.12.18-12.30.45:123]"
        );
    }

    #[test]
    fn ipv6_redacted_times_kept() {
        assert_eq!(redact_line("from fe80::1 ok"), "from <ip> ok");
        assert_eq!(redact_line("2001:db8:0:0:0:0:0:1"), "<ip>");
        assert_eq!(redact_line("at 12:30:45 done"), "at 12:30:45 done");
        assert_eq!(redact_line("12:30:45: error"), "12:30:45: error");
        assert_eq!(
            redact_line("Foo::Bar and LogNet::x"),
            "Foo::Bar and LogNet::x"
        );
    }

    #[test]
    fn user_paths_are_redacted() {
        assert_eq!(
            redact_line(r"C:\Users\bob\AppData\x.log"),
            r"C:\Users\<user>\AppData\x.log"
        );
        assert_eq!(
            redact_line(r"C:\Users\John Smith\Documents"),
            r"C:\Users\<user>\Documents"
        );
        assert_eq!(redact_line("c:/users/bob/x"), "c:/users/<user>/x");
        assert_eq!(
            redact_line("open /home/alice/.config"),
            "open /home/<user>/.config"
        );
        assert_eq!(redact_line("/Users/carol/Library"), "/Users/<user>/Library");
        assert_eq!(redact_line(r"C:\Users\bob"), r"C:\Users\<user>");
    }

    #[test]
    fn other_paths_are_kept() {
        assert_eq!(
            redact_line("/Game/Users/Map and C:\\Games"),
            "/Game/Users/Map and C:\\Games"
        );
        assert_eq!(redact_line("/home/ alone"), "/home/ alone");
    }

    #[test]
    fn secrets_are_redacted() {
        assert_eq!(redact_line("password=hunter2 ok"), "password=<redacted> ok");
        assert_eq!(redact_line("Token : abc123"), "Token : <redacted>");
        assert_eq!(
            redact_line(r#"{"api_key": "k-1", "x": 1}"#),
            r#"{"api_key": "<redacted>", "x": 1}"#
        );
        assert_eq!(
            redact_line("PWD=a;apikey=b&auth=c"),
            "PWD=<redacted>;apikey=<redacted>&auth=<redacted>"
        );
        assert_eq!(
            redact_line("session=s1 code: 42 secret=z passwd=p"),
            "session=<redacted> code: <redacted> secret=<redacted> passwd=<redacted>"
        );
        assert_eq!(
            redact_line("Authorization: Bearer abc.def"),
            "Authorization: <redacted>"
        );
        assert_eq!(redact_line("access_token=xyz"), "access_token=<redacted>");
    }

    #[test]
    fn unreal_options_keep_unrelated_diagnostics() {
        let line = "/Game/Rixe/Map?RiXeKeY=sample-key?RIXESEAT=sample-seat?game=Demo";
        let expected = "/Game/Rixe/Map?RiXeKeY=<redacted>?RIXESEAT=<redacted>?game=Demo";
        assert_eq!(redact_line(line), expected);
        assert_eq!(redact_line(expected), expected);
        assert_eq!(
            redact_line(r#"password="sample?piece""#),
            r#"password="<redacted>""#
        );
        assert_eq!(
            redact_line("RixeSeatCount=3 RixeKeyStatus=missing"),
            "RixeSeatCount=3 RixeKeyStatus=missing"
        );
    }

    #[test]
    fn standalone_codes_are_redacted_but_report_ids_are_kept() {
        let grouped = "rixe-aaaaa-aaaaa-aaaaa-aaaaa-aaaaa-aaaaa-aaaaa-aaaaa";
        let compact = format!("RIXE{}", "B".repeat(40));
        let report = "RIXE-20261218-1a2b3c4d";
        let line = format!("({grouped}) {compact} RIXE2:synthetic+data== {report}");
        assert_eq!(
            redact_line(&line),
            format!("(<redacted>) <redacted> RIXE2:<redacted> {report}")
        );
    }

    #[test]
    fn quoted_values_are_redacted_as_a_whole() {
        let line = r#"{"password":"synthetic words;part \"quoted\"?rest","game":"Demo"}"#;
        let clean = r#"{"password":"<redacted>","game":"Demo"}"#;
        assert_eq!(redact_line(line), clean);
        assert_eq!(redact_line(clean), clean);
        assert_eq!(
            redact_line(r#"password="truncated value"#),
            r#"password="<redacted>"#
        );
        assert_eq!(
            redact_line(r#"password="" status=ok"#),
            r#"password="" status=ok"#
        );
    }

    #[test]
    fn non_secrets_are_kept() {
        assert_eq!(redact_line("barcode=5 encode: 3"), "barcode=5 encode: 3");
        assert_eq!(
            redact_line("tokens=5 authentication: ok"),
            "tokens=5 authentication: ok"
        );
        assert_eq!(redact_line("the code was fine"), "the code was fine");
        assert_eq!(redact_line("token="), "token=");
        assert_eq!(redact_line("password=<redacted>"), "password=<redacted>");
    }

    #[test]
    fn chat_and_voice_lines_dropped() {
        assert!(is_private_line("LogRixe: [Chat] bob: hi"));
        assert!(is_private_line("rixe.test.chat hello: handled"));
        assert!(is_private_line("LogVoice: started"));
        assert!(is_private_line("VOICE link"));
        assert!(!is_private_line("LogNet: connected"));
    }

    #[test]
    fn unfinished_log_record_is_never_retained() {
        let text = "complete one\ncomplete two\nFakePerson@exa";
        assert_eq!(redact_logs(text, 1), "complete two\n");
        assert_eq!(redact_logs(text, 10), "complete one\ncomplete two\n");
        assert_eq!(redact_logs("FakePerson@exa", 10), "");
        assert_eq!(
            redact_logs("complete\r\nFakePerson@exa\r", 10),
            "complete\n"
        );
        assert_eq!(redact_logs("complete\n", 0), "");
    }

    #[test]
    fn logs_keep_last_n_lines_then_filter() {
        let text = "one\ntwo chat\nthree a@b.com\nfour\n";
        assert_eq!(redact_logs(text, 3), "three <email>\nfour\n");
        assert_eq!(redact_logs(text, 400), "one\nthree <email>\nfour\n");
        assert_eq!(redact_logs("", 5), "");
    }
}

#[cfg(test)]
mod leak_tests {
    use super::*;

    /// Also checks that a clean line stays as it is.
    fn check(cases: &[(&str, &str)]) {
        for (line, clean) in cases {
            assert_eq!(redact_line(line), *clean, "from {line}");
            assert_eq!(redact_line(clean), *clean, "second pass");
        }
    }

    #[test]
    fn addresses_glued_to_other_text() {
        check(&[
            ("peer ::ffff:192.168.1.20 up", "peer <ip> up"),
            ("[::ffff:192.0.2.5]:7777", "[<ip>]:7777"),
            ("Addr:fe80::1", "Addr:<ip>"),
            ("peer_10.0.0.1_7777", "peer_<ip>_7777"),
        ]);
    }

    #[test]
    fn accented_emails() {
        check(&[
            ("to jean.dupré@example.com.", "to <email>."),
            ("to bob@exämple.de", "to <email>"),
            ("to dupr\u{FFFD}@example.com", "to <email>"),
        ]);
    }

    #[test]
    fn profile_path_variants() {
        check(&[
            ("C:/Users/Test Person/x", "C:/Users/<user>/x"),
            (r"open C:\Users\Test Person", r"open C:\Users\<user>"),
            (r#""C:\\Users\\bob\\x""#, r#""C:\\Users\\<user>\\x""#),
            ("../../../Users/bob/Saved", "../../../Users/<user>/Saved"),
            (r"C:\Users\O'Brien\x", r"C:\Users\<user>\x"),
            (r"\\nas\Users\bob\x", r"\\nas\Users\<user>\x"),
            (r"'C:\Users\bob' missing", r"'C:\Users\<user>' missing"),
            ("/home/alice failed", "/home/<user> failed"),
        ]);
    }

    #[test]
    fn secret_name_variants() {
        check(&[
            ("accessToken=a1 x", "accessToken=<redacted> x"),
            ("clientSecret: a1", "clientSecret: <redacted>"),
            ("?joinCode=ABC123", "?joinCode=<redacted>"),
            (
                "session_id=a1 sessionId=b2",
                "session_id=<redacted> sessionId=<redacted>",
            ),
            ("Authorization: Token abc def", "Authorization: <redacted>"),
            (
                r#"-H "Authorization: Digest user=bob, x=1" ok"#,
                r#"-H "Authorization: <redacted>" ok"#,
            ),
            (
                r#"{\"password\":\"two words\",\"n\":1}"#,
                r#"{\"password\":\"<redacted>\",\"n\":1}"#,
            ),
            (
                "https://bob:pw@example.com/x",
                "https://<redacted>@example.com/x",
            ),
        ]);
    }

    #[test]
    fn names_written_by_unreal() {
        check(&[
            ("LogInit: Computer: TEST-PC", "LogInit: Computer: <user>"),
            ("LogInit: User: Test Person", "LogInit: User: <user>"),
            (
                "LogNet: Join succeeded: Test Person",
                "LogNet: Join succeeded: <user>",
            ),
            (
                "LogNet: Login request: ?Name=Test Person?x=1 userId: NULL:TEST-PC-1 platform: NULL",
                "LogNet: Login request: ?Name=<user>?x=1 userId: <redacted> platform: NULL",
            ),
            (
                "?Name=Test Person userId: A",
                "?Name=<user> userId: <redacted>",
            ),
            ("UniqueId: NULL:TEST-PC-1", "UniqueId: <redacted>"),
        ]);
    }

    #[test]
    fn useful_diagnostics_are_kept() {
        for line in [
            "ErrorCode: 3 ExitCode=1 StatusCode: 404",
            "LogGameSession: Warning: full",
            "LogInit: Build: 5.8.0",
            "at 12:30:45 Foo::Bar v1.2.3.4",
            "open https://example.com/a@b",
            "/Game/Users/Map",
        ] {
            assert_eq!(redact_line(line), line);
        }
    }

    #[test]
    fn email_punctuation_and_encoded_forms() {
        check(&[
            ("to fake!person@example.com", "to <email>"),
            ("to fake#person@example.com", "to <email>"),
            ("to fake=person@example.com", "to <email>"),
            ("to fake%40example.com", "to <email>"),
            ("to fake@192.0.2.1", "to <email>"),
            (
                "to fake%40example.com, next@192.0.2.2.",
                "to <email>, <email>.",
            ),
            ("progress=40% marker=%4", "progress=40% marker=%4"),
            ("ordinary ! # = punctuation", "ordinary ! # = punctuation"),
        ]);
    }

    #[test]
    fn email_forms_that_leaked() {
        check(&[
            ("to o'brien@example.com", "to <email>"),
            ("to jane.d’angelo@example.com.", "to <email>."),
            ("'bob@example.com'", "'<email>'"),
            ("to jose\u{301}@example.com", "to <email>"),
            ("to jean@example.xn--p1ai ok", "to <email> ok"),
        ]);
    }

    #[test]
    fn names_with_punctuation() {
        check(&[
            (
                "?Name=Test & Person userId: A",
                "?Name=<user> userId: <redacted>",
            ),
            (
                "?Name=Test \"TP\" Person?x=1 userId: A",
                "?Name=<user>?x=1 userId: <redacted>",
            ),
            ("?Name=Test&x=1", "?Name=<user>&x=1"),
            ("/home/o'brien/x", "/home/<user>/x"),
            ("'/home/alice' missing", "'/home/<user>' missing"),
        ]);
    }

    #[test]
    fn nul_bytes_do_not_hide_anything() {
        let text = "[C\0hat] hi\npass\0word=abc\n";
        assert_eq!(redact_logs(text, 10), "password=<redacted>\n");
    }
}

#[cfg(test)]
mod private_media_tests {
    use super::*;
    #[test]
    fn local_media_and_audio_device_details_not_exported() {
        let cases = [
            r#"LogAudio: Warning: open failed D:\Chill Mix\Fictional Private Song.wav"#,
            r#"LogAudio: Error: file="C:/Users/Test Person/Music/Private Album.MP3""#,
            r#"LogAudio: Warning: \\nas\Music\Secret name.ogg"#,
            r#"LogAudio: Error: /home/fake/Music/秘密.flac"#,
            r#"LogAudio: Error: file:///D:/music/track%20private.m4a"#,
            "LogRixeLocalMusic: Error: fictional path without suffix",
            "LogRixeAudioCheck: Warning: fictional mic device name",
            "LogAudio: Warning: lovely secret song.opus",
            "LogRixeLocalMusic: Display: private file selected",
        ];
        for line in cases {
            assert!(
                is_private_line(line),
                "must classify synthetic sensitive log"
            );
            assert!(
                redact_logs(&format!("{line}\n"), 10).is_empty(),
                "must not export private media"
            );
        }
    }
    #[test]
    fn normal_diagnostics_kept() {
        let text = "LogAudio: Warning: output failed code=3\nLogRenderer: Error: shader missing\nLogAsset: Warning: file.wavetable invalid\n";
        let report = redact_logs(text, 10);
        assert!(report.contains("output failed"));
        assert!(report.contains("shader missing"));
        assert!(report.contains("file.wavetable invalid"));
        assert!(report.contains("wavetable invalid"));
    }
}
