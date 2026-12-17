"""Reject tracked PDFs and ignored files. Run from the repository root."""

import os
import subprocess
import sys


def main() -> int:
    ignored = subprocess.check_output(["git", "ls-files", "-ci", "--exclude-standard", "-z"])
    pdfs = subprocess.check_output(["git", "ls-files", "-z", "--", ":(icase)*.pdf"])
    # Search staged blobs, including binary files, even if the working copy differs.
    headers = subprocess.run(["git", "grep", "--cached", "-alz", "^%PDF"], stdout=subprocess.PIPE)
    if headers.returncode not in (0, 1):  # 1 means no matches
        headers.check_returncode()

    blocked = set((ignored + pdfs + headers.stdout).split(b"\0")) - {b""}
    for path in sorted(blocked):
        print(f"Tracked PDF or ignored file: {os.fsdecode(path)!r}", file=sys.stderr)
    return int(bool(blocked))


if __name__ == "__main__":
    sys.exit(main())
