//! Hand-written argument parsing and subcommands.

use crate::queue;
use crate::report::{self, NewInput};
use crate::{Error, Result, STATUS};
use std::io::Write;
use std::path::PathBuf;
use std::time::SystemTime;

pub const HELP: &str = "\
rixe-bugreport: prepares a LOCAL bug report (spec 69). It never sends anything:
it only writes files on this PC; you decide whether to send them.

USAGE
  rixe-bugreport new --category <crash|visual|audio|controls|network|interface|gameplay>
                     --description <text> [--steps <text>] [--expected <text>] [--observed <text>]
                     [--with-system-info] [--game-version <v>] [--build <b>]
                     [--log <path>]... [--log-lines <n>] [--attach <png/jpg path>]...
  rixe-bugreport preview <id>
  rixe-bugreport list
  rixe-bugreport amend <id> --note <text>
  rixe-bugreport delete <id>
  rixe-bugreport purge
  rixe-bugreport --help

Every subcommand accepts --queue <dir> (default: the RIXE\\BugReports folder under
%LOCALAPPDATA% on Windows, or $XDG_DATA_HOME / ~/.local/share elsewhere).
System information, logs and attachments are included only when you ask for them.
Exit codes: 0 ok, 2 usage error, 1 other error.
";

struct Parsed {
    positional: Vec<String>,
    values: Vec<(String, String)>,
    switches: Vec<String>,
}

impl Parsed {
    fn get(&self, name: &str) -> Option<&str> {
        self.values
            .iter()
            .rev()
            .find(|(k, _)| k == name)
            .map(|(_, v)| v.as_str())
    }

    fn all(&self, name: &str) -> impl Iterator<Item = &str> {
        self.values
            .iter()
            .filter(move |(k, _)| k == name)
            .map(|(_, v)| v.as_str())
    }

    fn has(&self, name: &str) -> bool {
        self.switches.iter().any(|s| s == name)
    }

    fn text(&self, name: &str) -> String {
        self.get(name).unwrap_or_default().to_string()
    }

    fn id(&self) -> Result<&str> {
        match self.positional.as_slice() {
            [id] => Ok(id),
            _ => Err(Error::Usage("expected exactly one report id".into())),
        }
    }

    fn no_positional(&self) -> Result<()> {
        match self.positional.first() {
            Some(extra) => Err(Error::Usage(format!("unexpected argument {extra:?}"))),
            None => Ok(()),
        }
    }
}

fn parse(args: &[String], value_flags: &[&str], switch_flags: &[&str]) -> Result<Parsed> {
    let mut parsed = Parsed {
        positional: vec![],
        values: vec![],
        switches: vec![],
    };
    let mut it = args.iter();
    while let Some(arg) = it.next() {
        let Some(flag) = arg.strip_prefix("--") else {
            if arg.starts_with('-') && arg.len() > 1 {
                return Err(Error::Usage(format!("unknown flag {arg}")));
            }
            parsed.positional.push(arg.clone());
            continue;
        };
        let (name, inline) = match flag.split_once('=') {
            Some((n, v)) => (n, Some(v.to_string())),
            None => (flag, None),
        };
        if name == "queue" || value_flags.contains(&name) {
            let value = match inline {
                Some(v) => v,
                None => it
                    .next()
                    .cloned()
                    .ok_or_else(|| Error::Usage(format!("--{name} needs a value")))?,
            };
            parsed.values.push((name.to_string(), value));
        } else if switch_flags.contains(&name) && inline.is_none() {
            parsed.switches.push(name.to_string());
        } else {
            return Err(Error::Usage(format!("unknown flag --{name}")));
        }
    }
    Ok(parsed)
}

pub fn run(args: &[String], out: &mut dyn Write) -> Result<()> {
    run_at(args, SystemTime::now(), out)
}

pub fn run_at(args: &[String], now: SystemTime, out: &mut dyn Write) -> Result<()> {
    let secs = queue::unix_seconds(now);
    let Some((command, rest)) = args.split_first() else {
        return Err(Error::Usage("missing subcommand".into()));
    };
    let say = |out: &mut dyn Write, text: &str| writeln!(out, "{text}").map_err(Error::from);
    let queue_of = |p: &Parsed| -> Result<PathBuf> {
        p.get("queue")
            .map_or_else(queue::default_queue_dir, |q| Ok(PathBuf::from(q)))
    };
    match command.as_str() {
        "--help" | "-h" | "help" => write!(out, "{HELP}").map_err(Error::from),
        "new" => {
            let p = parse(
                rest,
                &[
                    "category",
                    "description",
                    "steps",
                    "expected",
                    "observed",
                    "game-version",
                    "build",
                    "log",
                    "log-lines",
                    "attach",
                ],
                &["with-system-info"],
            )?;
            p.no_positional()?;
            let log_lines = p
                .get("log-lines")
                .map(|v| match v.trim().parse::<usize>() {
                    Ok(n) if n > 0 => Ok(n),
                    _ => Err(Error::Usage(
                        "--log-lines must be a positive integer".into(),
                    )),
                })
                .transpose()?;
            let input = NewInput {
                category: p
                    .get("category")
                    .ok_or_else(|| Error::Usage("--category is required".into()))?
                    .to_string(),
                description: p
                    .get("description")
                    .ok_or_else(|| Error::Usage("--description is required".into()))?
                    .to_string(),
                steps: p.text("steps"),
                expected: p.text("expected"),
                observed: p.text("observed"),
                with_system_info: p.has("with-system-info"),
                game_version: p.text("game-version"),
                build: p.text("build"),
                logs: p.all("log").map(PathBuf::from).collect(),
                log_lines,
                attachments: p.all("attach").map(PathBuf::from).collect(),
            };
            let queue = queue_of(&p)?;
            let created = report::create(&queue, &input, secs)?;
            if created.duplicate {
                say(
                    out,
                    &format!("Identical report already queued: {}", created.id),
                )?;
            } else {
                say(
                    out,
                    &format!("Report {} created in {}", created.id, queue.display()),
                )?;
            }
            say(out, &format!("Status: {STATUS}"))?;
            say(
                out,
                &report::preview(&queue::resolve(&queue, &created.id)?)?,
            )
        }
        "preview" | "delete" | "amend" => {
            let p = parse(rest, if command == "amend" { &["note"] } else { &[] }, &[])?;
            let (queue, id) = (queue_of(&p)?, p.id()?);
            match command.as_str() {
                "preview" => say(out, &report::preview(&queue::resolve(&queue, id)?)?),
                "delete" => {
                    queue::delete(&queue, id)?;
                    say(out, &format!("Deleted {id}"))
                }
                _ => {
                    let note = p
                        .get("note")
                        .ok_or_else(|| Error::Usage("--note is required".into()))?;
                    report::amend(&queue::resolve(&queue, id)?, note, secs)?;
                    say(out, &format!("Note added to {id}. Status: {STATUS}"))
                }
            }
        }
        "list" | "purge" => {
            let p = parse(rest, &[], &[])?;
            p.no_positional()?;
            let queue = queue_of(&p)?;
            if command == "purge" {
                let n = queue::purge(&queue)?;
                return say(out, &format!("Deleted {n} report folder(s)"));
            }
            let entries = queue::list(&queue)?;
            if entries.is_empty() {
                return say(out, "No queued reports");
            }
            for e in entries {
                say(
                    out,
                    &format!("{}  {:<9}  {}  {}", e.id, e.category, e.date, e.status),
                )?;
            }
            Ok(())
        }
        other => Err(Error::Usage(format!("unknown subcommand {other:?}"))),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::{Duration, UNIX_EPOCH};

    fn run_ok(args: &[&str]) -> String {
        let mut out = Vec::new();
        let owned: Vec<String> = args.iter().map(|s| s.to_string()).collect();
        run_at(
            &owned,
            UNIX_EPOCH + Duration::from_secs(1_781_740_800),
            &mut out,
        )
        .unwrap();
        String::from_utf8(out).unwrap()
    }

    fn run_err(args: &[&str]) -> Error {
        let owned: Vec<String> = args.iter().map(|s| s.to_string()).collect();
        run_at(&owned, SystemTime::now(), &mut Vec::new()).unwrap_err()
    }

    #[test]
    fn usage_errors() {
        let q = tempfile::tempdir().unwrap();
        let qd = q.path().to_str().unwrap();
        assert!(matches!(run_err(&[]), Error::Usage(_)));
        assert!(matches!(run_err(&["frobnicate"]), Error::Usage(_)));
        assert!(matches!(
            run_err(&["new", "--category", "crash", "--queue", qd]),
            Error::Usage(_)
        ));
        assert!(matches!(
            run_err(&[
                "new",
                "--category",
                "crash",
                "--description",
                " ",
                "--queue",
                qd
            ]),
            Error::Usage(_)
        ));
        assert!(matches!(
            run_err(&[
                "new",
                "--category",
                "nope",
                "--description",
                "x",
                "--queue",
                qd
            ]),
            Error::Usage(_)
        ));
        assert!(matches!(
            run_err(&["new", "--category", "crash", "--description", "x", "--wat"]),
            Error::Usage(_)
        ));
        assert!(matches!(
            run_err(&[
                "new",
                "--category",
                "crash",
                "--description",
                "x",
                "--log-lines",
                "0"
            ]),
            Error::Usage(_)
        ));
        assert!(matches!(run_err(&["list", "--queue"]), Error::Usage(_)));
        assert!(matches!(
            run_err(&["list", "extra", "--queue", qd]),
            Error::Usage(_)
        ));
        assert!(matches!(
            run_err(&["delete", "--queue", qd]),
            Error::Usage(_)
        ));
        assert!(matches!(
            run_err(&["amend", "RIXE-20260618-aaaaaaaa", "--queue", qd]),
            Error::Usage(_)
        ));
        assert!(run_ok(&["--help"]).contains("never sends anything"));
    }

    #[test]
    fn full_flow() {
        let q = tempfile::tempdir().unwrap();
        let qd = q.path().to_str().unwrap();
        let created = run_ok(&[
            "new",
            "--category",
            "Audio",
            "--description=no sound",
            "--queue",
            qd,
        ]);
        assert!(created.contains("Status: prepared locally, not sent"));
        assert!(created.contains("no sound"));
        let id = created.split_whitespace().nth(1).unwrap().to_string();
        let dup = run_ok(&[
            "new",
            "--category",
            "audio",
            "--description",
            "no sound",
            "--queue",
            qd,
        ]);
        assert!(dup.contains(&format!("already queued: {id}")));
        let listed = run_ok(&["list", "--queue", qd]);
        assert!(
            listed.contains(&id)
                && listed.contains("audio")
                && listed.contains("2026-06-18")
                && listed.contains(STATUS)
        );
        run_ok(&["amend", &id, "--note", "again", "--queue", qd]);
        assert!(run_ok(&["preview", &id, "--queue", qd]).contains("again"));
        assert!(matches!(
            run_err(&["delete", "../x", "--queue", qd]),
            Error::Usage(_)
        ));
        run_ok(&["delete", &id, "--queue", qd]);
        assert!(run_ok(&["list", "--queue", qd]).contains("No queued reports"));
        run_ok(&[
            "new",
            "--category",
            "crash",
            "--description",
            "x",
            "--queue",
            qd,
        ]);
        assert!(run_ok(&["purge", "--queue", qd]).contains("Deleted 1"));
    }
}
