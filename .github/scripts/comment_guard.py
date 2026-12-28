#!/usr/bin/env python3
"""Removes comments that tell people to run a program downloaded from the internet.

Run by the workflow "Comment guard" on every new or edited comment and issue. It reads the event that GitHub
hands over (a JSON file), never executes anything of it, and acts through the REST API with the workflow's own token:

  a comment        -> deleted, and a warning is posted in its place
  an issue's text  -> replaced by a notice, the issue closed and locked

The repository's owner, members and collaborators are never touched.

Local check:  python -I comment_guard.py --check <file with a text>   (prints the rule that fits, or "clean")
"""
import json
import os
import re
import sys
import urllib.request

TRUSTED = {"OWNER", "MEMBER", "COLLABORATOR"}

DOWNLOAD = r"(?:\birm\b|\biwr\b|invoke-restmethod|invoke-webrequest|\bcurl(?:\.exe)?\b|\bwget\b|downloadstring|downloadfile|downloaddata|net\.webclient|start-bitstransfer|bitsadmin)"
RUN = r"(?:\biex\b|invoke-expression|start-process|\bsaps\b|\bstart\b\s+[\"']?\$|&\s*\(|\|\s*(?:iex|invoke-expression)\b)"

RULES = [
    ("a PowerShell command that downloads something and runs it",
     re.compile(r"(?:\biex\b|invoke-expression)[\s\S]{0,300}?" + DOWNLOAD + r"|" + DOWNLOAD + r"[\s\S]{0,300}?(?:\|\s*(?:iex|invoke-expression)\b|;\s*(?:start-process|saps|&)\s)")),
    ("a hidden or encoded PowerShell command",
     re.compile(r"powershell(?:\.exe)?[^\n]{0,200}?\s-(?:e|ec|enc|encodedcommand)\s+[a-z0-9+/=]{40,}|powershell(?:\.exe)?[^\n]{0,200}?-w(?:indowstyle)?\s+hidden")),
    ("a Windows command that runs a program from the internet",
     re.compile(r"\bmshta(?:\.exe)?\s+[\"']?(?:https?:|javascript:|vbscript:)|\bregsvr32\b[^\n]{0,120}/i:\s*https?:|\brundll32\b[^\n]{0,120}javascript:|\bcertutil\b[^\n]{0,120}-urlcache|\bbitsadmin\b[^\n]{0,120}/transfer|\bmsiexec\b[^\n]{0,80}/i\s+[\"']?https?:")),
    ("a shell command that downloads something and runs it",
     re.compile(r"\b(?:curl|wget)\b[^\n|]{0,300}\|\s*(?:sudo\s+)?(?:ba|z|da|k)?sh\b|\b(?:ba|z)?sh\s+-c\s+[\"']?\$\(\s*(?:curl|wget)\b|base64\s+(?:-d|--decode)\b[^\n|]{0,200}\|\s*(?:sudo\s+)?(?:ba|z)?sh\b|\bosascript\b[^\n]{0,200}\bcurl\b")),
    ("a download behind a password",
     re.compile(r"(?:pass(?:word)?|pwd)\s*[:=]\s*\S+[\s\S]{0,400}?https?://\S+\.(?:zip|rar|7z|exe|msi|scr)\b|https?://\S+\.(?:zip|rar|7z|exe|msi|scr)\b[\s\S]{0,400}?(?:pass(?:word)?|pwd)\s*[:=]\s*\S+")),
]

# our own attachments (logs.zip, a configuration's zip) are no "download behind a password"
OURS = re.compile(r"https://github\.com/(?:user-attachments/files/\d+|zurek-jiri/LibreOrgan/)\S*", re.I)


def normalised(text):
    text = text or ""
    text = re.sub(r"[\u200b\u200c\u200d\u2060\ufeff]", "", text)   # invisible characters put between letters
    text = text.replace("`", "").replace("^", "")                    # PowerShell's and cmd's escape marks inside a word (and code marks)
    return text.lower()


def verdict(text):
    """The name of the rule the text fits, or an empty string."""
    plain = normalised(text)
    for name, rule in RULES:
        subject = OURS.sub(" ", plain) if name == "a download behind a password" else plain
        if rule.search(subject):
            return name
    return ""


def api(method, url, token, payload=None):
    data = json.dumps(payload).encode("utf-8") if payload is not None else None
    request = urllib.request.Request(url, data=data, method=method)
    request.add_header("Authorization", "Bearer " + token)
    request.add_header("Accept", "application/vnd.github+json")
    request.add_header("X-GitHub-Api-Version", "2022-11-28")
    request.add_header("User-Agent", "comment-guard")
    if data is not None:
        request.add_header("Content-Type", "application/json")
    with urllib.request.urlopen(request, timeout=30) as answer:
        return answer.status


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "--check":
        with open(sys.argv[2], encoding="utf-8", errors="replace") as handle:
            print(verdict(handle.read()) or "clean")
        return 0

    with open(os.environ["GITHUB_EVENT_PATH"], encoding="utf-8") as handle:
        event = json.load(handle)
    token = os.environ["GITHUB_TOKEN"]
    repository = os.environ["GITHUB_REPOSITORY"]
    base = "https://api.github.com/repos/" + repository
    issue = event.get("issue") or {}
    number = issue.get("number")
    comment = event.get("comment")
    subject = comment if comment is not None else issue
    author = ((subject.get("user") or {}).get("login")) or "?"
    association = subject.get("author_association") or ""
    if association in TRUSTED or author.endswith("[bot]"):
        print("left alone: written by " + author + " (" + (association or "a bot") + ")")
        return 0
    found = verdict(subject.get("body") or "")
    if comment is None and not found:
        found = verdict(issue.get("title") or "")
    if not found:
        print("clean")
        return 0

    warning = ("**A comment was removed automatically.** It was written by the account `" + author + "` and contained " + found + ".\n\n"
               "If you received it by e-mail: **do not run it.** It is not from the maintainers of LibreOrgan - we never ask anybody "
               "to paste commands into PowerShell, a terminal or the Run dialog, and we never send programs to download. "
               "If you have run it already, scan the computer with an antivirus and change your passwords.\n\n"
               "Quotations of such a command are removed as well - please do not paste it here.")
    if comment is not None:
        print("removing comment " + str(comment.get("id")) + " by " + author + ": " + found)
        api("DELETE", base + "/issues/comments/" + str(comment["id"]), token)
        api("POST", base + "/issues/" + str(number) + "/comments", token, {"body": warning})
    else:
        print("emptying issue " + str(number) + " by " + author + ": " + found)
        api("PATCH", base + "/issues/" + str(number), token,
            {"title": "[removed automatically]", "body": "*This text was removed automatically: it contained " + found + ".*",
             "state": "closed", "state_reason": "not_planned"})
        api("POST", base + "/issues/" + str(number) + "/comments", token,
            {"body": warning.replace("A comment was removed", "The text of this issue was removed")})
        try:
            api("PUT", base + "/issues/" + str(number) + "/lock", token, {"lock_reason": "spam"})
        except Exception as problem:   # locking is a courtesy; the text is gone already
            print("not locked: " + str(problem))
    return 0


if __name__ == "__main__":
    sys.exit(main())
