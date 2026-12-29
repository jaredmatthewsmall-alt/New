#!/usr/bin/env python3
"""Send a file to a Google Drive resumable-upload address and print Drive's reply."""
import argparse
import mimetypes
import sys
import urllib.error
import urllib.request
from pathlib import Path
from urllib.parse import urlsplit


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--url", required=True, help="'location' header from the start request")
    parser.add_argument("--file", required=True, type=Path)
    args = parser.parse_args()

    # Receipts are private: only ever send them to Google.
    url = urlsplit(args.url)
    host = url.hostname or ""
    if url.scheme != "https" or not host.endswith(".googleapis.com"):
        sys.exit("Refusing to upload: not an https googleapis.com address")
    try:
        data = args.file.read_bytes()
    except OSError as error:
        sys.exit(f"Cannot read file: {error}")
    if not data:
        sys.exit("Refusing to upload an empty file")

    kind = mimetypes.guess_type(args.file.name)[0] or "application/octet-stream"
    request = urllib.request.Request(args.url, data=data, method="PUT", headers={"Content-Type": kind})
    try:
        with urllib.request.urlopen(request, timeout=120) as response:
            print(response.read().decode())
    except urllib.error.HTTPError as error:
        sys.exit(f"Drive returned HTTP {error.code}: {error.read().decode(errors='replace')[:500]}")
    except OSError as error:
        sys.exit(f"Upload did not complete (check the folder before retrying): {error}")


if __name__ == "__main__":
    main()
