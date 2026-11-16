"""MkDocs hook: enforce the affiliate parts-link policy (ADR 0005).

Settings live in `extra.parts_links` of the site config:

    parts_links:
      disclosure: "Some part links are ..."   # must appear on any page that links a retailer
      programs:                                # one entry per affiliate program
        amazon:
          hosts: [amazon.com, www.amazon.com, amzn.to]
          product: '/dp/([A-Z0-9]{10})'        # regex; group 1 is the product id
          tag_parameter: tag                   # optional; the query parameter holding the tag
      parts:                                   # the allowlist
        - name: Twidec LT-3 footswitch
          amazon: B07VBLRK6V

Every warning fails a `mkdocs build --strict`. A warning is raised when:

- a link to a program's host is not an allowlisted product of that program;
- a program's links don't all carry the same tag (the value of its
  `tag_parameter`, or the whole query string if it has none, e.g. before the
  program's referral format is known), checked across the whole site and
  per program, so one program can be tagged while another is still plain;
- a page links to any program's host but lacks the disclosure sentence.
"""

import logging
import re
from collections import defaultdict
from urllib.parse import parse_qsl, urlencode, urlsplit

log = logging.getLogger("mkdocs.hooks.parts_links")

URL = re.compile(r"https?://[^\s)<>\]\"'`]+")

_settings = None
_tags = defaultdict(lambda: defaultdict(list))  # program -> tag -> [(page, url)]


class _Program:
    def __init__(self, name, spec, parts):
        self.name = name
        self.hosts = {h.lower() for h in spec["hosts"]}
        self.product = re.compile(spec["product"])
        self.allowed = {str(p[name]) for p in parts if name in p}
        self.tag_parameter = spec.get("tag_parameter")

    def product_id(self, url):
        match = self.product.search(urlsplit(url).path)
        return match.group(1) if match else None

    def tag(self, url):
        query = parse_qsl(urlsplit(url).query, keep_blank_values=True)
        if self.tag_parameter:
            values = [v for k, v in query if k == self.tag_parameter]
            return f"{self.tag_parameter}={values[0]}" if values else ""
        return urlencode(sorted(query))


def _squash(text):
    return " ".join(text.split())


def on_config(config):
    global _settings
    _tags.clear()
    raw = config["extra"].get("parts_links")
    if not raw:
        _settings = None
        return config
    parts = raw.get("parts", [])
    _settings = {
        "disclosure": _squash(raw["disclosure"]),
        "programs": [_Program(name, spec, parts) for name, spec in raw["programs"].items()],
    }
    return config


def _program_for(url):
    host = (urlsplit(url).hostname or "").lower()
    for program in _settings["programs"]:
        if host in program.hosts:
            return program
    return None


def on_page_markdown(markdown, page, config, files):
    if not _settings:
        return markdown
    where = page.file.src_uri
    linked = False
    for url in URL.findall(markdown):
        url = url.rstrip(".,;:")
        program = _program_for(url)
        if not program:
            continue
        linked = True
        product = program.product_id(url)
        if product not in program.allowed:
            log.warning(
                f"{where}: {url} is not on the parts allowlist for {program.name} "
                f"(product {product or 'unknown'}). Only the core parts and their vetted "
                f"alternatives may be linked; add it to extra.parts_links.parts if it is one."
            )
        _tags[program.name][program.tag(url)].append((where, url))
    if linked and _settings["disclosure"] not in _squash(markdown):
        log.warning(
            f"{where}: links to a retailer but lacks the affiliate disclosure "
            f"(extra.parts_links.disclosure): \"{_settings['disclosure']}\""
        )
    return markdown


def on_env(env, config, files):
    if not _settings:
        return env
    for program, by_tag in _tags.items():
        if len(by_tag) <= 1:
            continue
        variants = []
        for tag, uses in sorted(by_tag.items()):
            label = tag or "no tag"
            examples = ", ".join(f"{page} ({url})" for page, url in uses[:3])
            variants.append(f"  {label}: {examples}")
        log.warning(
            f"{program} links don't all carry the same tag; add the same tag or "
            f"referral code to every {program} link, or none:\n" + "\n".join(variants)
        )
    return env
