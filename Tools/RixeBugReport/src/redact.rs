//! Hand-written log redaction (no regex). Each rule works on chars, never on bytes.

const SECRET_KEYS: [&str; 14] = [
    "authorization",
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
];

/// Keeps the last `keep` lines, drops chat and voice lines, redacts the rest.
pub fn redact_logs(text: &str, keep: usize) -> String {
    let lines: Vec<&str> = text.lines().collect();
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
    let s = redact_secrets(line);
    let s = redact_paths(&s);
    let s = redact_emails(&s);
    let s = redact_ipv6(&s);
    redact_ipv4(&s)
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
        if (i == 0 || !c[i - 1].is_ascii_alphanumeric())
            && let Some((key_end, key)) = match_key(&lower, i)
            && let Some((value_start, value_end)) =
                value_span(&c, key_end, matches!(key, "rixekey" | "rixeseat"))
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

fn value_span(c: &[char], key_end: usize, unreal_option: bool) -> Option<(usize, usize)> {
    // Unreal separates successive travel options with '?' rather than '&'.
    let end_value = |ch| is_value_end(ch) || (unreal_option && ch == '?');
    let mut j = key_end;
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
    while j < c.len() && !end_value(c[j]) {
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
        if is_sep(c[i]) && (i == 0 || !(word_char(c[i - 1]) || c[i - 1] == '.')) {
            let marker = ["users", "home"].iter().find(|m| {
                let len = m.chars().count();
                i + 1 + len < n
                    && lower[i + 1..i + 1 + len].iter().copied().eq(m.chars())
                    && is_sep(c[i + 1 + len])
            });
            if let Some(m) = marker {
                let start = i + 2 + m.len();
                let end = name_end(&c, start, c[i]);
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

/// Windows names may contain spaces: with `\` separators take everything up to the next `\`.
fn name_end(c: &[char], start: usize, sep: char) -> usize {
    let quote_or_sep = |ch: char| is_sep(ch) || ch == '"' || ch == '\'';
    let mut j = start;
    if sep == '\\' && c[start..].contains(&'\\') {
        while j < c.len() && !quote_or_sep(c[j]) {
            j += 1;
        }
    } else {
        while j < c.len() && !quote_or_sep(c[j]) && !c[j].is_whitespace() {
            j += 1;
        }
    }
    j
}

pub fn redact_emails(s: &str) -> String {
    let c: Vec<char> = s.chars().collect();
    let local = |ch: char| ch.is_ascii_alphanumeric() || matches!(ch, '.' | '_' | '%' | '+' | '-');
    let domain = |ch: char| ch.is_ascii_alphanumeric() || ch == '.' || ch == '-';
    let mut out = String::new();
    let mut last = 0;
    for i in 0..c.len() {
        if c[i] != '@' || i < last {
            continue;
        }
        let mut l = i;
        while l > last && local(c[l - 1]) {
            l -= 1;
        }
        let mut r = i + 1;
        while r < c.len() && domain(c[r]) {
            r += 1;
        }
        while r > i + 1 && matches!(c[r - 1], '.' | '-') {
            r -= 1;
        }
        let host: String = c[i + 1..r].iter().collect();
        let labels: Vec<&str> = host.split('.').collect();
        let tld_ok = labels
            .last()
            .is_some_and(|t| t.len() >= 2 && t.chars().all(|ch| ch.is_ascii_alphabetic()));
        if l < i && labels.len() >= 2 && labels.iter().all(|x| !x.is_empty()) && tld_ok {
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
        let before_ok = i == 0 || !word_char(c[i - 1]);
        let after_ok = j >= n || !word_char(c[j]);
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
        let mut e = j;
        if e - i >= 2 && c[e - 1] == ':' && c[e - 2] != ':' {
            e -= 1;
        }
        let before_ok = i == 0 || !word_char(c[i - 1]);
        let after_ok = j >= n || !word_char(c[j]);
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
    fn logs_keep_last_n_lines_then_filter() {
        let text = "one\ntwo chat\nthree a@b.com\nfour\n";
        assert_eq!(redact_logs(text, 3), "three <email>\nfour\n");
        assert_eq!(redact_logs(text, 400), "one\nthree <email>\nfour\n");
        assert_eq!(redact_logs("", 5), "");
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
                redact_logs(line, 10).is_empty(),
                "must not export private media"
            );
        }
    }
    #[test]
    fn normal_diagnostics_kept() {
        let text = "LogAudio: Warning: output failed code=3\nLogRenderer: Error: shader missing\nLogAsset: Warning: file.wavetable invalid";
        let report = redact_logs(text, 10);
        assert!(report.contains("output failed"));
        assert!(report.contains("shader missing"));
        assert!(report.contains("wavetable invalid"));
    }
}
