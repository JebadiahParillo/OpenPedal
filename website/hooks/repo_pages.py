"""MkDocs hook: publish the repository's Markdown as the site, unchanged.

The Markdown in the repository is the only copy of the documentation and must
keep rendering on GitHub, so this hook adapts it at build time instead:

- Repository files outside `docs/` (the README, CONTEXT.md, other READMEs)
  are added as site pages, from `extra.repo_pages.pages` ({repo path: site path}).
- Relative links (inline, with or without a title, and reference-style
  definitions; not images, and not inside code) are resolved against the
  file's place in the repository. A link to a file that is a site page
  becomes a link to that page; a link to any other existing file or folder
  (source, licences, ADRs left out of the site) becomes its GitHub URL; a
  link out of `docs/` to a missing file, or out of the repository, is a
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

# [text](target "title"), with one level of brackets allowed in the text.
INLINE_LINK = re.compile(
    r"(?P<bang>!?)(?P<text>\[(?:[^\[\]]|\[[^\[\]]*\])*\]\(\s*)"
    r"(?P<target>[^)\s]+)(?P<rest>(?:\s+(?:\"[^\"]*\"|'[^']*'))?\s*\))"
)
# [label]: target "title"
REFERENCE = re.compile(r"^(?P<lead> {0,3}\[[^\]]+\]:\s*<?)(?P<target>[^\s>]+)(?P<rest>.*)$")
CODE_SPAN = re.compile(r"(`+)(?:.*?)\1")
FENCE = re.compile(r"^\s*(?P<marker>`{3,}|~{3,})")
SCHEME = re.compile(r"^[a-zA-Z][a-zA-Z0-9+.-]*:")
ALERT = re.compile(r"^>\s*\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*$", re.IGNORECASE)
ADMONITION = {"note": "note", "tip": "tip", "important": "info",
              "warning": "warning", "caution": "danger"}

_state = {}


def on_config(config):
    settings = config["extra"].get("repo_pages") or {}
    config_dir = Path(config.config_file_path).resolve().parent
    root = (config_dir / settings.get("root", ".")).resolve()
    extra_pages = dict(settings.get("pages") or {})
    _state.update(
        root=root,
        docs_prefix=Path(config.docs_dir).resolve().relative_to(root).as_posix(),
        branch=settings.get("branch", "main"),
        repo_url=(config.repo_url or "").rstrip("/"),
        extra_pages=extra_pages,
        repo_for_site={site: repo for repo, site in extra_pages.items()},
        site_for_repo={},
    )
    return config


def on_files(files, config):
    for repo_path, site_path in _state["extra_pages"].items():
        files.append(File.generated(config, site_path,
                                    abs_src_path=str(_state["root"] / repo_path)))
    repo_for_site = _state["repo_for_site"]
    for file in files.documentation_pages():
        repo_path = repo_for_site.setdefault(file.src_uri, f"{_state['docs_prefix']}/{file.src_uri}")
        _state["site_for_repo"][repo_path] = file.src_uri
    return files


def _rewrite(target, page_repo, page_site):
    """The site's version of a link `target` written in the file `page_repo`."""
    if SCHEME.match(target) or target.startswith(("#", "/")):
        return target
    before, hash_, anchor = target.partition("#")
    path, qmark, query = before.partition("?")
    if not path:
        return target
    suffix = qmark + query + hash_ + anchor
    repo_path = posixpath.normpath(posixpath.join(posixpath.dirname(page_repo), path))
    if repo_path == ".." or repo_path.startswith("../"):
        log.warning(f"{page_site}: link to '{target}' points outside the repository")
        return target
    if repo_path in _state["site_for_repo"]:
        site_target = _state["site_for_repo"][repo_path]
        return posixpath.relpath(site_target, posixpath.dirname(page_site) or ".") + suffix
    on_disk = _state["root"] / repo_path
    if on_disk.exists():
        kind = "tree" if on_disk.is_dir() else "blob"
        url = f"{_state['repo_url']}/{kind}/{_state['branch']}/{repo_path}"
        return url + ("/" if path.endswith("/") else "") + suffix
    docs = _state["docs_prefix"]
    if repo_path != docs and not repo_path.startswith(docs + "/"):
        log.warning(f"{page_site}: link to '{target}' points to a missing file ({repo_path})")
    # A missing file inside docs/ is left for MkDocs' own link check.
    return target


def _rewrite_line(line, page_repo, page_site):
    reference = REFERENCE.match(line)
    if reference:
        return (reference["lead"] + _rewrite(reference["target"], page_repo, page_site)
                + reference["rest"])

    code = [span.span() for span in CODE_SPAN.finditer(line)]

    def inline(match):
        # Leave images to MkDocs, and leave links written inside inline code
        # (a link whose text contains code still counts).
        if match["bang"] or any(start <= match.start() < end for start, end in code):
            return match[0]
        return match["text"] + _rewrite(match["target"], page_repo, page_site) + match["rest"]

    return INLINE_LINK.sub(inline, line)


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
    lines, fence = [], None  # fence: the marker of the open code block, if any
    for line in markdown.split("\n"):
        opener = FENCE.match(line)
        if fence:
            if opener and opener["marker"][0] == fence[0] and len(opener["marker"]) >= len(fence) \
                    and not line.strip().strip(fence[0]):
                fence = None
        elif opener:
            fence = opener["marker"]
        else:
            line = _rewrite_line(line, page_repo, page_site)
        lines.append(line)
    return "\n".join(_convert_alerts(lines))
