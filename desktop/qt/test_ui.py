#!/usr/bin/env python3
"""Qt workflow smoke test against an isolated HTTP stub; no working database touched."""
import http.server, json, os, subprocess, sys, threading
projects, tasks, entries = [], [], []
active = None
class API(http.server.BaseHTTPRequestHandler):
    def log_message(self, *args): pass
    def do_GET(self): self.handle_api()
    def do_POST(self): self.handle_api()
    def do_PATCH(self): self.handle_api()
    def do_DELETE(self): self.handle_api()
    def handle_api(self):
        global active
        path = self.path.split('?')[0]
        body = json.loads(self.rfile.read(int(self.headers.get('Content-Length', 0))) or b'{}')
        value = None
        if path == '/auth/login': value = {'access_token': 'isolated-test-token'}
        elif path == '/projects':
            if self.command == 'POST': projects.append(dict(body, id='project-1', is_completed=False))
            value = projects if self.command == 'GET' else projects[-1]
        elif path == '/projects/project-1/tasks':
            if self.command == 'POST': tasks.append(dict(body, id='task-1', project_id='project-1', is_completed=False, is_paused=False))
            value = tasks if self.command == 'GET' else tasks[-1]
        elif path == '/time-entries/active': value = active
        elif path in ('/time-entries/start', '/time-entries/resume'):
            active = dict(id='timer-entry', task_id='task-1', started_at='2026-11-01T10:00:00Z', ended_at=None)
            tasks[0]['is_paused'] = False
            value = active
        elif path in ('/time-entries/pause', '/time-entries/stop'):
            if active:
                entries.append(dict(active, ended_at='2026-11-01T11:00:00Z'))
            active = None
            tasks[0]['is_paused'] = path.endswith('/pause')
            value = {'task': tasks[0], 'time_entry': None}
        elif path == '/time-entries':
            if self.command == 'POST': entries.append(dict(body, id='manual-entry'))
            value = entries if self.command == 'GET' else entries[-1]
        elif path == '/reports': value = dict(total_seconds=3600, timezone='Europe/Moscow', items=[dict(project_name='Qt project', duration_seconds=3600)])
        else:
            self.send_error(404); return
        data=json.dumps(value).encode();self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),API)
threading.Thread(target=server.serve_forever,daemon=True).start()
try:
    env=dict(os.environ, TRACKER_API_URL=f'http://127.0.0.1:{server.server_port}', QT_QPA_PLATFORM='offscreen')
    result=subprocess.run([sys.argv[1]],env=env,timeout=40)
    sys.exit(result.returncode)
finally: server.shutdown()
