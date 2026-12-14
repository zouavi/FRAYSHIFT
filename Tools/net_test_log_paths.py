"""Allocate distinct log paths without removing previous network-test evidence."""
from pathlib import Path
import re
from uuid import uuid4


def plan_log_paths(log_dir: Path, tag: str | None, remote_host_log: Path | None = None):
    if tag is None:
        tag = f"netcond-{uuid4().hex}"
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,64}", tag):
        raise ValueError("--tag must contain 1-64 ASCII letters, digits, underscores or hyphens")
    clients = tuple(log_dir / f"{tag}_{name}.log" for name in ("clientA", "clientB", "clientA2"))
    host = remote_host_log if remote_host_log is not None else log_dir / f"{tag}_host.log"
    local = clients if remote_host_log is not None else (host, *clients)
    if remote_host_log is not None and any(p.resolve() == host.resolve() for p in clients):
        raise ValueError("remote host log must differ from each client log")
    if any(p.exists() or p.is_symlink() for p in local):
        raise ValueError("test log already exists; choose a fresh --tag or omit it")
    return host, *clients
