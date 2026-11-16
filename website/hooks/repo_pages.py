"""MkDocs hook: publish the repository's Markdown as the site, unchanged.

The Markdown in the repository is the only copy of the documentation and must
keep rendering on GitHub, so this hook adapts it at build time instead:

- Repository files outside `docs/` (the README, CONTEXT.md, other READMEs)
  are added as site pages, from `extra.repo_pages.pages` ({repo path: site path}).
- Relative links are resolved against the file's place in the repository.
  A link to a file that is a site page becomes a link to that page; a link to
  any other existing file or folder (source, licences, ADRs left out of the
  site) becomes its GitHub URL; a link out of `docs/` to a missing file is a
  warning, so a strict build fails.
- GitHub alerts (`> [!WARNING]` ...) become Material admonitions.

Settings, in the site config:

    repo_url: https://github.com/owner/repo
    extra:
      repo_pages:
        root: .          # the repository root, relative to the config file
        branch: main     # the branch GitHub links point at
        pages:
          README.md: index.md
"""

import logging
import posixpath
import re
from pathlib import Path

from mkdocs.structure.files import File

log = logging.getLogger("mkdocs.hooks.repo_pages")

LINK = re.compile(r"(?<!\!)(\]\()([^)\s]+)(\))")
FENCE = re.compile(r"^\s*(```|~~~)")
ALERT = re.compile(r"^>\s*\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*$", re.IGNORECASE)
ADMONITION = {"note": "note", "tip": "tip", "important": "info",
              "warning": "warning", "caution": "danger"}

_state = {}


def on_config(config):
    settings = config["extra"].get("repo_pages") or {}
    config_dir = Path(config.config_file_path).resolve().parent
    root = (config_dir / settings.get("root", ".")).resolve()
    docs_dir = Path(config.docs_dir).resolve()
    _state.update(
        root=root,
        docs_prefix=docs_dir.relative_to(root).as_posix(),
        branch=settings.get("branch", "main"),
        repo_url=(config.repo_url or "").rstrip("/"),
        extra_pages=dict(settings.get("pages") or {}),
        site_for_repo={},
        repo_for_site={},
    )
    return config


def on_files(files, config):
    for repo_path, site_path in _state["extra_pages"].items():
        files.append(File.generated(config, site_path,
                                    abs_src_path=str(_state["root"] / repo_path)))
    site_for_repo, repo_for_site = _state["site_for_repo"], _state["repo_for_site"]
    for file in files.documentation_pages():
        repo_path = next((r for r, s in _state["extra_pages"].items() if s == file.src_uri),
                         f"{_state['docs_prefix']}/{file.src_uri}")
        site_for_repo[repo_path] = file.src_uri
        repo_for_site[file.src_uri] = repo_path
    return files


def _rewrite_link(target, page_repo, page_site, where):
    if re.match(r"^[a-zA-Z][a-zA-Z0-9+.-]*:", target) or target.startswith(("#", "/")):
        return target
    path, hash_, anchor = target.partition("#")
    if not path:
        return target
    folder = path.endswith("/")
    repo_path = posixpath.normpath(posixpath.join(posixpath.dirname(page_repo), path))
    if repo_path in _state["site_for_repo"]:
        site_target = _state["site_for_repo"][repo_path]
        rel = posixpath.relpath(site_target, posixpath.dirname(page_site) or ".")
        return rel + hash_ + anchor
    on_disk = _state["root"] / repo_path
    inside_docs = repo_path == _state["docs_prefix"] or repo_path.startswith(_state["docs_prefix"] + "/")
    if on_disk.exists() and not repo_path.startswith(".."):
        kind = "tree" if on_disk.is_dir() else "blob"
        url = f"{_state['repo_url']}/{kind}/{_state['branch']}/{repo_path}"
        return url + ("/" if folder else "") + hash_ + anchor
    if not inside_docs:
        log.warning(f"{where}: link to '{target}' points to a missing file ({repo_path})")
    return target


def _convert_alerts(lines):
    out, i = [], 0
    while i < len(lines):
        match = ALERT.match(lines[i])
        if not match:
            out.append(lines[i])
            i += 1
            continue
        out.append(f"!!! {ADMONITION[match.group(1).lower()]}")
        i += 1
        while i < len(lines) and lines[i].startswith(">"):
            body = lines[i][1:]
            out.append("    " + (body[1:] if body.startswith(" ") else body))
            i += 1
        out.append("")
    return out


def on_page_markdown(markdown, page, config, files):
    page_site = page.file.src_uri
    page_repo = _state["repo_for_site"].get(page_site, f"{_state['docs_prefix']}/{page_site}")
    lines, in_fence = [], False
    for line in markdown.split("\n"):
        if FENCE.match(line):
            in_fence = not in_fence
        elif not in_fence:
            line = LINK.sub(lambda m: m.group(1) + _rewrite_link(m.group(2), page_repo, page_site,
                                                                 page_site) + m.group(3), line)
        lines.append(line)
    return "\n".join(_convert_alerts(lines))
