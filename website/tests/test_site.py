"""Tests for the documentation site, at its one seam: a strict MkDocs build.

Each test builds either the real site or a small throwaway site (a fixture)
with `mkdocs build --strict` and checks only what a maintainer would see:
whether the build passes, the warning it prints, and the HTML it writes.

Run from the repository root, with the docs requirements installed:

    python -m unittest discover -s website/tests -v
"""

import json
import os
import subprocess
import sys
import tempfile
import textwrap
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
HOOKS = REPO / "website" / "hooks"

DISCLOSURE = "Some part links are affiliate links; any equivalent part works."

# A fixture's parts-link settings: two programs and a tiny allowlist,
# independent of the real parts list.
FIXTURE_PARTS = {
    "disclosure": DISCLOSURE,
    "programs": {
        "amazon": {
            "hosts": ["amazon.com", "www.amazon.com", "smile.amazon.com", "amzn.to", "a.co"],
            "product": r"/(?:dp|gp/product)/([A-Z0-9]{10})",
            "tag_parameter": "tag",
        },
        "seeed": {
            "hosts": ["seeedstudio.com", "www.seeedstudio.com"],
            "product": r"-p-(\d+)\.html",
            # No tag_parameter: the whole query string is compared.
        },
    },
    "parts": [
        {"name": "Fixture pedal", "amazon": "B000000001"},
        {"name": "Fixture battery", "amazon": "B000000002"},
        {"name": "Fixture board", "seeed": "1111", "amazon": "B000000003"},
    ],
}

PEDAL = "https://www.amazon.com/dp/B000000001"
BATTERY = "https://www.amazon.com/dp/B000000002"
BOARD = "https://www.seeedstudio.com/Fixture-Board-p-1111.html"


def run_build(config_file, site_dir):
    return subprocess.run(
        [sys.executable, "-m", "mkdocs", "build", "--strict",
         "-f", str(config_file), "-d", str(site_dir)],
        cwd=config_file.parent, capture_output=True, text=True,
    )


class Fixture:
    """A throwaway site: a repo root with docs/ and an mkdocs.yml."""

    def __init__(self, pages, repo_files=None, parts=FIXTURE_PARTS):
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        for path, text in {**(repo_files or {})}.items():
            self._write(self.root / path, text)
        for path, text in pages.items():
            self._write(self.root / "docs" / path, text)
        config = {
            "site_name": "Fixture",
            "site_url": "https://example.github.io/fixture/",
            "repo_url": "https://github.com/example/fixture",
            "docs_dir": "docs",
            "theme": {"name": "mkdocs"},
            "markdown_extensions": ["admonition", "toc"],
            "hooks": [str(HOOKS / "repo_pages.py"), str(HOOKS / "parts_links.py")],
            "validation": {"links": {"anchors": "warn", "unrecognized_links": "warn"}},
            "extra": {"repo_pages": {"root": ".", "branch": "main", "pages": {}},
                      "parts_links": parts},
        }
        # JSON is valid YAML, so no YAML library is needed here.
        self.config = self.root / "mkdocs.yml"
        self.config.write_text(json.dumps(config), encoding="utf-8")
        self.site = self.root / "site"
        self.result = run_build(self.config, self.site)

    @staticmethod
    def _write(path, text):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(textwrap.dedent(text), encoding="utf-8")

    @property
    def output(self):
        return self.result.stdout + self.result.stderr

    def html(self, page="index.html"):
        return (self.site / page).read_text(encoding="utf-8")

    def close(self):
        self._tmp.cleanup()


class SiteTestCase(unittest.TestCase):
    def build(self, pages, **kwargs):
        fixture = Fixture(pages, **kwargs)
        self.addCleanup(fixture.close)
        return fixture

    def assertBuilds(self, fixture):
        self.assertEqual(fixture.result.returncode, 0,
                         "expected a clean strict build:\n" + fixture.output)

    def assertFailsWith(self, fixture, *fragments):
        self.assertNotEqual(fixture.result.returncode, 0,
                            "expected the strict build to fail:\n" + fixture.output)
        for fragment in fragments:
            self.assertIn(fragment, fixture.output)


def page(*links, disclosure=True):
    lines = [f"- [part {i}]({url})" for i, url in enumerate(links)]
    if disclosure:
        lines += ["", DISCLOSURE]
    return "# Parts\n\n" + "\n".join(lines) + "\n"


class PartsLinkPolicy(SiteTestCase):
    def test_allowlisted_plain_links_with_disclosure_build(self):
        self.assertBuilds(self.build({"index.md": page(PEDAL, BATTERY, BOARD)}))

    def test_amazon_product_not_on_the_allowlist_fails(self):
        site = self.build({"index.md": page(PEDAL, "https://www.amazon.com/dp/B0FILAMENT")})
        self.assertFailsWith(site, "index.md", "B0FILAMENT", "not on the parts allowlist")

    def test_amazon_link_without_a_product_fails(self):
        site = self.build({"index.md": page("https://amzn.to/3abcdef")})
        self.assertFailsWith(site, "index.md", "amzn.to/3abcdef", "not on the parts allowlist")

    def test_seeed_product_not_on_the_allowlist_fails(self):
        site = self.build({"index.md": page(BOARD, "https://www.seeedstudio.com/Grove-p-9999.html")})
        self.assertFailsWith(site, "index.md", "9999", "not on the parts allowlist")

    def test_other_seeed_hosts_are_not_store_links(self):
        # The Arduino board index and the wiki are not products to buy.
        site = self.build({"index.md": "# Setup\n\n"
                           "<https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json>\n\n"
                           "[wiki](https://wiki.seeedstudio.com/XIAO_BLE/)\n"})
        self.assertBuilds(site)

    def test_different_amazon_tags_fail(self):
        site = self.build({"index.md": page(PEDAL + "?tag=one-20", BATTERY + "?tag=two-20")})
        self.assertFailsWith(site, "amazon", "same tag")

    def test_some_amazon_links_tagged_and_some_plain_fails(self):
        site = self.build({"index.md": page(PEDAL + "?tag=one-20", BATTERY)})
        self.assertFailsWith(site, "amazon", "same tag", BATTERY)

    def test_tags_must_match_across_pages(self):
        site = self.build({"index.md": page(PEDAL + "?tag=one-20"),
                           "other.md": page(BATTERY)})
        self.assertFailsWith(site, "amazon", "other.md")

    def test_different_seeed_referral_codes_fail(self):
        site = self.build({"index.md": page(BOARD + "?ref=aaa"),
                           "other.md": page(BOARD + "?ref=bbb")})
        self.assertFailsWith(site, "seeed", "same tag")

    def test_short_and_alternate_amazon_hosts_are_checked(self):
        for url in ("https://a.co/d/abc123", "https://smile.amazon.com/dp/B0FILAMENT"):
            with self.subTest(url=url):
                site = self.build({"index.md": page(url)})
                self.assertFailsWith(site, "not on the parts allowlist")

    def test_only_the_configured_tag_parameter_counts(self):
        # Amazon's variant selector (?th=1) isn't a tag.
        site = self.build({"index.md": page(PEDAL + "?th=1&tag=one-20", BATTERY + "?tag=one-20")})
        self.assertBuilds(site)

    def test_amazon_tagged_while_seeed_is_plain_builds(self):
        site = self.build({"index.md": page(PEDAL + "?tag=one-20", BATTERY + "?tag=one-20", BOARD)})
        self.assertBuilds(site)

    def test_page_with_retailer_links_and_no_disclosure_fails(self):
        site = self.build({"index.md": page(PEDAL, disclosure=False)})
        self.assertFailsWith(site, "index.md", "disclosure")

    def test_disclosure_may_wrap_across_lines(self):
        wrapped = DISCLOSURE.replace("; ", ";\n")
        site = self.build({"index.md": f"# Parts\n\n[pedal]({PEDAL})\n\n{wrapped}\n"})
        self.assertBuilds(site)

    def test_page_without_retailer_links_needs_no_disclosure(self):
        self.assertBuilds(self.build({"index.md": "# Hello\n\nNo parts here.\n"}))


class RepoPages(SiteTestCase):
    def test_link_out_of_docs_to_a_missing_file_fails(self):
        site = self.build({"index.md": "# Hi\n\nSee [the notes](../missing.md).\n"})
        self.assertFailsWith(site, "index.md", "../missing.md")

    def test_link_out_of_docs_to_a_repo_file_goes_to_github(self):
        site = self.build({"index.md": "# Hi\n\nSee [the workflow](../ci/build.yml#L3).\n"},
                          repo_files={"ci/build.yml": "on: push\n"})
        self.assertBuilds(site)
        self.assertIn('href="https://github.com/example/fixture/blob/main/ci/build.yml#L3"',
                      site.html())

    def test_link_out_of_docs_to_a_folder_goes_to_github_tree(self):
        site = self.build({"index.md": "# Hi\n\nSee [the tools](../tools/).\n"},
                          repo_files={"tools/a.py": "pass\n"})
        self.assertBuilds(site)
        self.assertIn('href="https://github.com/example/fixture/tree/main/tools/"', site.html())

    def test_repo_file_included_as_a_page_is_linked_as_that_page(self):
        site = self.build({"guide.md": "# Guide\n\nTerms are in [the glossary](../TERMS.md#pedal).\n"},
                          repo_files={"README.md": "# Home\n\nRead [the guide](docs/guide.md).\n",
                                      "TERMS.md": "# Terms\n\n## Pedal\n\nThe switch.\n"})
        # Re-run with the two repo files included as pages.
        site = self._with_pages(site, {"README.md": "index.md", "TERMS.md": "glossary.md"})
        self.assertBuilds(site)
        self.assertIn('href="../glossary/#pedal"', site.html("guide/index.html"))
        self.assertIn('href="guide/"', site.html())

    def test_included_page_with_a_missing_anchor_fails(self):
        site = self.build({"guide.md": "# Guide\n\n[x](../TERMS.md#nothing-here)\n"},
                          repo_files={"README.md": "# Home\n",
                                      "TERMS.md": "# Terms\n\n## Pedal\n"})
        site = self._with_pages(site, {"README.md": "index.md", "TERMS.md": "glossary.md"})
        self.assertFailsWith(site, "nothing-here")

    def test_docs_file_left_out_of_the_site_links_to_github(self):
        site = self.build({"index.md": "# Hi\n\nSee [ADR 1](adr/0001-x.md).\n",
                           "adr/0001-x.md": "# ADR 1\n"})
        site = self._with_config(site, exclude_docs="adr/\n")
        self.assertBuilds(site)
        self.assertIn('href="https://github.com/example/fixture/blob/main/docs/adr/0001-x.md"',
                      site.html())

    def test_image_links_are_left_alone(self):
        site = self.build({"index.md": "# Hi\n\n![photo](img/pedal.png)\n",
                           "img/pedal.png": "not really a png"})
        self.assertBuilds(site)
        self.assertIn('src="img/pedal.png"', site.html())

    def test_links_with_titles_queries_and_references_are_rewritten(self):
        site = self.build({"index.md": "# Hi\n\n"
                           '[a](../ci/build.yml "The build") and [b](../ci/build.yml?plain=1) '
                           "and [c][ref].\n\n[ref]: ../ci/build.yml\n"},
                          repo_files={"ci/build.yml": "on: push\n"})
        self.assertBuilds(site)
        html = site.html()
        url = "https://github.com/example/fixture/blob/main/ci/build.yml"
        self.assertIn(f'href="{url}" title="The build"', html)
        self.assertIn(f'href="{url}?plain=1"', html)
        self.assertEqual(html.count(f'href="{url}'), 3)

    def test_link_whose_text_is_code_is_rewritten(self):
        site = self.build({"index.md": "# Hi\n\nSee [`build.yml`](../ci/build.yml).\n"},
                          repo_files={"ci/build.yml": "on: push\n"})
        self.assertBuilds(site)
        self.assertIn('href="https://github.com/example/fixture/blob/main/ci/build.yml"',
                      site.html())

    def test_links_in_code_are_left_alone(self):
        site = self.build({"index.md": "# Hi\n\nWrite `[x](../missing.md)` like this.\n\n"
                           "~~~markdown\n```\n[y](../missing.md)\n```\n~~~\n"})
        self.assertBuilds(site)

    def test_link_out_of_the_repository_fails(self):
        site = self.build({"index.md": "# Hi\n\n[x](../../outside.md)\n"})
        self.assertFailsWith(site, "../../outside.md", "outside the repository")

    def test_github_alert_renders_as_an_admonition(self):
        site = self.build({"index.md": "# Hi\n\n> [!WARNING]\n> **Not yet checked.** Careful.\n"})
        self.assertBuilds(site)
        html = site.html()
        self.assertIn('class="admonition warning"', html)
        self.assertIn("<strong>Not yet checked.</strong> Careful.", html)
        self.assertNotIn("[!WARNING]", html)

    # Helpers that rewrite a fixture's config and build it again.
    def _with_pages(self, fixture, pages):
        config = json.loads(fixture.config.read_text(encoding="utf-8"))
        config["extra"]["repo_pages"]["pages"] = pages
        return self._rebuild(fixture, config)

    def _with_config(self, fixture, **settings):
        config = json.loads(fixture.config.read_text(encoding="utf-8"))
        config.update(settings)
        return self._rebuild(fixture, config)

    def _rebuild(self, fixture, config):
        fixture.config.write_text(json.dumps(config), encoding="utf-8")
        fixture.result = run_build(fixture.config, fixture.site)
        return fixture


class RealSite(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls._tmp = tempfile.TemporaryDirectory()
        cls.site = Path(cls._tmp.name)
        cls.result = run_build(REPO / "mkdocs.yml", cls.site)

    @classmethod
    def tearDownClass(cls):
        cls._tmp.cleanup()

    def html(self, page):
        return (self.site / page).read_text(encoding="utf-8")

    def test_builds_clean_in_strict_mode(self):
        self.assertEqual(self.result.returncode, 0, self.result.stdout + self.result.stderr)

    def test_readme_is_the_home_page_and_context_the_glossary(self):
        self.assertIn("MacroPedal", self.html("index.html"))
        self.assertIn("Multi-press Window", self.html("glossary/index.html"))

    def test_download_page_points_to_github_releases_and_hosts_no_binaries(self):
        self.assertIn("https://github.com/JebadiahParillo/MacroPedal/releases/latest",
                      self.html("download/index.html"))
        binaries = [p for p in self.site.rglob("*")
                    if p.suffix.lower() in {".uf2", ".exe", ".zip", ".3mf", ".stl", ".step"}]
        self.assertEqual(binaries, [])

    def test_adrs_and_agent_notes_are_not_published(self):
        self.assertFalse((self.site / "adr").exists())
        self.assertFalse((self.site / "agents").exists())

    def test_build_guide_warning_is_an_admonition(self):
        self.assertIn('class="admonition warning"', self.html("build-guide/index.html"))

    def test_footer_states_the_licences(self):
        html = self.html("index.html")
        self.assertIn("CERN-OHL-P", html)
        self.assertIn("MIT", html)


if __name__ == "__main__":
    unittest.main()
