"""Reliable sources: which sites count, and how their text is read.

The search itself is done by the browser with the user's search engine. Here the results are filtered: only sites of the
list are opened (public bodies, universities, encyclopedias, news agencies and official documentation).
"""
import os
import re
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from html.parser import HTMLParser
from urllib.parse import urlparse

from . import __version__, db, memory

# Public administration, universities and international bodies, in any country.
OFFICIAL = re.compile(r"(^|\.)((gov|gob|gub|gouv|edu|ac|mil|jus|leg)(\.[a-z]{2})?|int)$")
SITES = set("""wikipedia.org wikidata.org britannica.com rae.es europa.eu un.org worldbank.org imf.org oecd.org iso.org ieee.org
nature.com science.org scielo.org redalyc.org pubmed.ncbi.nlm.nih.gov thelancet.com nejm.org bmj.com cochrane.org plos.org
mayoclinic.org clevelandclinic.org msdmanuals.com redcross.org reuters.com apnews.com afp.com efe.com bbc.com bbc.co.uk dw.com
npr.org rtve.es telam.com.ar chequeado.com snopes.com nationalgeographic.com nationalgeographic.com.es smithsonianmag.com
esa.int cern.ch python.org mozilla.org w3.org kernel.org qt.io microsoft.com debian.org ubuntu.com system76.com godotengine.org
fifa.com olympics.com""".split())
TEST = set(os.environ.get("QUICKZAP_TRUSTED", "").split())  # tests only: also accepts http
MAX_PAGES, MAX_BYTES = 4, 1_500_000


def host_of(url):
    host = (urlparse(str(url)).hostname or "").lower()
    return host[4:] if host.startswith("www.") else host


def trusted(url):
    host, scheme = host_of(url), urlparse(str(url)).scheme
    if host in TEST and scheme in ("http", "https"):
        return True
    if scheme != "https" or not host:
        return False
    mine = SITES | set(db.get_settings()["trusted_sites"])
    parts = host.split(".")
    return bool(OFFICIAL.search(host)) or any(".".join(parts[i:]) in mine for i in range(len(parts) - 1))


class _Text(HTMLParser):
    SKIP = {"script", "style", "nav", "header", "footer", "aside", "form", "noscript", "svg", "button", "select", "template"}
    BLOCK = {"p", "div", "li", "br", "tr", "h1", "h2", "h3", "h4", "section", "article", "td", "th", "dd", "dt"}

    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.out, self.skipping = [], 0

    def handle_starttag(self, tag, attrs):
        if tag in self.SKIP:
            self.skipping += 1
        elif tag in self.BLOCK:
            self.out.append("\n")

    def handle_endtag(self, tag):
        if tag in self.SKIP and self.skipping:
            self.skipping -= 1

    def handle_data(self, data):
        if not self.skipping:
            self.out.append(data)


def html_to_text(html):
    p = _Text()
    p.feed(html)
    text = re.sub(r"[ \t\r\f\v\xa0]+", " ", "".join(p.out))
    return re.sub(r"\s*\n\s*", "\n", text).strip()


def read_page(url):
    """Text of a page of the list, or '' if it cannot be read or it redirects elsewhere."""
    req = urllib.request.Request(url, headers={"User-Agent": "Quickzap/%s (local assistant; reads one page per question)" % __version__,
                                               "Accept": "text/html,text/plain"})
    try:
        with urllib.request.urlopen(req, timeout=8) as r:
            kind = r.headers.get_content_type()
            if not trusted(r.geturl()) or kind not in ("text/html", "text/plain", "application/xhtml+xml"):
                return ""
            text = r.read(MAX_BYTES).decode(r.headers.get_content_charset() or "utf-8", "replace")
            return text if kind == "text/plain" else html_to_text(text)
    except (OSError, ValueError, LookupError):
        return ""


def gather(results, question):
    """The reliable results, one per site, with the part of each page that talks about the question."""
    chosen, sites = [], set()
    for r in results:
        if trusted(r["url"]) and host_of(r["url"]) not in sites and len(chosen) < MAX_PAGES:
            sites.add(host_of(r["url"]))
            chosen.append(r)
    if not chosen:
        return []
    with ThreadPoolExecutor(MAX_PAGES) as pool:
        pages = list(pool.map(lambda r: read_page(r["url"]), chosen))
    wanted = memory.terms(question)
    out = []
    for r, page in zip(chosen, pages):
        ranked = sorted(memory.split(page), key=lambda p: -memory.coverage(wanted, p))[:2] if page else []
        text = "\n".join([r["text"]] + [p for p in ranked if memory.coverage(wanted, p) >= 0.34])
        out.append({**r, "text": text, "full": page or r["text"]})
    return out
