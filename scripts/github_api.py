"""Use Git's configured credential helper without printing credentials."""
import json
import os
from pathlib import Path
import subprocess
import sys
import urllib.request
import urllib.parse


class GitHubRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        redirected = super().redirect_request(req, fp, code, msg, headers, newurl)
        if urllib.parse.urlsplit(newurl).hostname != urllib.parse.urlsplit(req.full_url).hostname:
            redirected.remove_header('Authorization')
        return redirected

method, endpoint = sys.argv[1:3]
result = subprocess.run(['git', 'credential', 'fill'],
                        input='protocol=https\nhost=github.com\n\n', text=True,
                        capture_output=True, check=True,
                        env=dict(os.environ, GIT_TERMINAL_PROMPT='0'))
credentials = dict(line.split('=', 1) for line in result.stdout.splitlines() if '=' in line)
headers = {'Authorization': 'Bearer ' + credentials['password'],
           'Accept': 'application/vnd.github+json', 'User-Agent': 'KoboChess-release'}
payload = None
if len(sys.argv) > 3 and sys.argv[3] != '-':
    payload = Path(sys.argv[3]).read_bytes()
    headers['Content-Type'] = 'application/json' if sys.argv[3].endswith('.json') else 'application/octet-stream'
url = endpoint if endpoint.startswith('https://') else 'https://api.github.com/repos/mosestyle/KoboChess/' + endpoint
request = urllib.request.Request(url, data=payload, method=method, headers=headers)
with urllib.request.build_opener(GitHubRedirect()).open(request, timeout=180) as response:
    content = response.read()
if len(sys.argv) > 4:
    Path(sys.argv[4]).write_bytes(content)
    print('Saved', sys.argv[4])
else:
    print(content.decode() if content else 'OK')
