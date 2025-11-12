import socketserver
import threading
import json
import os
import time
import socket
from src.common import send_json, recv_json

METADATA_FILE = 'metadata.json'
USERS_FILE = 'users.json'

class NameServerHandler(socketserver.BaseRequestHandler):
    def handle(self):
        msg = recv_json(self.request)
        if not msg:
            return
        action = msg.get('action')
        resp = {'status':'error','reason':'unknown action'}
        ns = self.server

        if action == 'REGISTER_STORAGE':
            host = msg.get('host')
            port = msg.get('port')
            sid = ns.register_storage(host, port)
            resp = {'status':'ok','storage_id':sid}

        elif action == 'CREATE':
            username = msg.get('username')
            filename = msg.get('filename')
            try:
                ns.create_file(filename, username)
                resp = {'status':'ok'}
            except Exception as e:
                resp = {'status':'error','reason':str(e)}

        elif action == 'GET_LOCATION':
            filename = msg.get('filename')
            username = msg.get('username')
            info = ns.get_file_info(filename)
            if info is None:
                resp = {'status':'error','reason':'not found'}
            else:
                # Check read access
                if username not in info.get('access', {}):
                    resp = {'status':'error','reason':'permission denied'}
                else:
                    # Update last access time
                    info['last_access'] = time.time()
                    ns._save()
                    resp = {'status':'ok','storage':info['storage']}

        elif action == 'VIEW':
            username = msg.get('username')
            flags = msg.get('flags','')
            resp = {'status':'ok','files': ns.view(username, flags)}

        elif action == 'LIST_USERS':
            resp = {'status':'ok','users': ns.list_users()}

        elif action == 'ADDACCESS':
            username = msg.get('username')
            filename = msg.get('filename')
            target = msg.get('target')
            mode = msg.get('mode')
            try:
                ns.add_access(filename, username, target, mode)
                resp = {'status':'ok'}
            except Exception as e:
                resp = {'status':'error','reason':str(e)}

        elif action == 'REMACCESS':
            username = msg.get('username')
            filename = msg.get('filename')
            target = msg.get('target')
            try:
                ns.remove_access(filename, username, target)
                resp = {'status':'ok'}
            except Exception as e:
                resp = {'status':'error','reason':str(e)}

        elif action == 'CHECK_WRITE_ACCESS':
            filename = msg.get('filename')
            username = msg.get('username')
            info = ns.get_file_info(filename)
            if info is None:
                resp = {'status':'error','reason':'not found'}
            elif username not in info.get('access', {}):
                resp = {'status':'error','reason':'permission denied'}
            elif not info.get('access', {}).get(username, {}).get('w', False):
                resp = {'status':'error','reason':'write access denied'}
            else:
                resp = {'status':'ok','storage':info['storage']}

        elif action == 'UPDATE_FILE_STATS':
            filename = msg.get('filename')
            word_count = msg.get('word_count', 0)
            char_count = msg.get('char_count', 0)
            if filename in ns.metadata:
                ns.metadata[filename]['word_count'] = word_count
                ns.metadata[filename]['char_count'] = char_count
                ns.metadata[filename]['last_modified'] = time.time()
                ns._save()
                resp = {'status':'ok'}
            else:
                resp = {'status':'error','reason':'not found'}

        elif action == 'INFO':
            filename = msg.get('filename')
            username = msg.get('username')
            info = ns.info(filename)
            if info is None:
                resp = {'status':'error','reason':'not found'}
            else:
                # Anyone can view INFO if they have any access
                resp = {'status':'ok','info':info}

        elif action == 'DELETE':
            username = msg.get('username')
            filename = msg.get('filename')
            try:
                ns.delete(filename, username)
                resp = {'status':'ok'}
            except Exception as e:
                resp = {'status':'error','reason':str(e)}

        elif action == 'GET_FILE_FOR_EXEC':
            filename = msg.get('filename')
            username = msg.get('username')
            info = ns.get_file_info(filename)
            if info is None:
                resp = {'status':'error','reason':'not found'}
            elif username not in info.get('access', {}):
                resp = {'status':'error','reason':'permission denied'}
            else:
                storage = info['storage']
                try:
                    s = socket.socket()
                    s.connect((storage['host'], storage['port']))
                    send_json(s, {'action':'GET_CONTENT','filename':filename})
                    data = recv_json(s)
                    s.close()
                    if not data:
                        resp = {'status':'error','reason':'no response from storage'}
                    else:
                        content = data.get('content','')
                        # Execute on nameserver
                        import subprocess
                        try:
                            proc = subprocess.run(content, shell=True, capture_output=True, text=True, timeout=30)
                            resp = {'status':'ok','stdout':proc.stdout,'stderr':proc.stderr,'returncode':proc.returncode}
                        except subprocess.TimeoutExpired:
                            resp = {'status':'error','reason':'execution timeout'}
                        except Exception as e:
                            resp = {'status':'error','reason':f'exec failed: {str(e)}'}
                except Exception as e:
                    resp = {'status':'error','reason': str(e)}

        else:
            resp = {'status':'error','reason':'unsupported action'}

        try:
            send_json(self.request, resp)
        except Exception:
            pass

class NameServer(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    def __init__(self, addr):
        super().__init__(addr, NameServerHandler)
        self.lock = threading.Lock()
        self.storages = {}  # id -> {'host','port'}
        self.next_storage_id = 1
        self.metadata = {}
        self.users = set()
        self._load()

    def _load(self):
        if os.path.exists(METADATA_FILE):
            with open(METADATA_FILE,'r') as f:
                self.metadata = json.load(f)
        if os.path.exists(USERS_FILE):
            with open(USERS_FILE,'r') as f:
                self.users = set(json.load(f))
        else:
            self.users = set(['alice','bob','carol'])
            with open(USERS_FILE,'w') as f:
                json.dump(list(self.users), f)

    def _save(self):
        with open(METADATA_FILE,'w') as f:
            json.dump(self.metadata, f)

    def register_storage(self, host, port):
        with self.lock:
            sid = f'store{self.next_storage_id}'
            self.next_storage_id += 1
            self.storages[sid] = {'host':host, 'port':port}
            return sid

    def create_file(self, filename, owner):
        if owner not in self.users:
            raise Exception('unknown user')
        if filename in self.metadata:
            raise Exception('file exists')
        if not self.storages:
            raise Exception('no storage registered')
        sid, s = next(iter(self.storages.items()))
        self.metadata[filename] = {
            'owner': owner,
            'storage': {'id': sid, 'host': s['host'], 'port': s['port']},
            'access': {owner: {'r':True,'w':True}},
            'last_access': time.time(),
            'last_modified': time.time(),
            'word_count': 0,
            'char_count': 0,
        }
        self._save()
        sconn = socket.socket()
        sconn.connect((s['host'], s['port']))
        send_json(sconn, {'action':'CREATE_FILE','filename':filename})
        recv_json(sconn)
        sconn.close()

    def get_file_info(self, filename):
        return self.metadata.get(filename)

    def view(self, username, flags):
        files = []
        for fname, meta in self.metadata.items():
            if '-a' in flags or username in meta.get('access',{}):
                entry = {'filename':fname}
                if '-l' in flags:
                    import datetime
                    last_access = meta.get('last_access', 0)
                    last_modified = meta.get('last_modified', 0)
                    entry.update({
                        'owner': meta['owner'],
                        'word_count': meta.get('word_count', 0),
                        'char_count': meta.get('char_count', 0),
                        'last_access': datetime.datetime.fromtimestamp(last_access).strftime('%Y-%m-%d %H:%M:%S') if last_access else 'N/A',
                        'last_modified': datetime.datetime.fromtimestamp(last_modified).strftime('%Y-%m-%d %H:%M:%S') if last_modified else 'N/A'
                    })
                files.append(entry)
        return files

    def list_users(self):
        return list(self.users)

    def add_access(self, filename, username, target, mode):
        if filename not in self.metadata:
            raise Exception('file not found')
        meta = self.metadata[filename]
        if meta['owner'] != username:
            raise Exception('only owner can add access')
        if target not in self.users:
            raise Exception('target user unknown')
        if mode == 'R':
            meta['access'].setdefault(target, {})['r'] = True
        elif mode == 'W':
            meta['access'].setdefault(target, {})['r'] = True
            meta['access'][target]['w'] = True
        else:
            raise Exception('invalid mode')
        self._save()

    def remove_access(self, filename, username, target):
        if filename not in self.metadata:
            raise Exception('file not found')
        meta = self.metadata[filename]
        if meta['owner'] != username:
            raise Exception('only owner can remove access')
        if target in meta['access']:
            del meta['access'][target]
            self._save()

    def info(self, filename):
        if filename not in self.metadata:
            return None
        meta = self.metadata[filename]
        import datetime
        # Format comprehensive info
        access_list = []
        for user, perms in meta.get('access', {}).items():
            perm_str = 'RW' if perms.get('w') else 'R'
            access_list.append(f"{user}:{perm_str}")
        
        return {
            'filename': filename,
            'owner': meta.get('owner'),
            'word_count': meta.get('word_count', 0),
            'char_count': meta.get('char_count', 0),
            'last_access': datetime.datetime.fromtimestamp(meta.get('last_access', 0)).strftime('%Y-%m-%d %H:%M:%S') if meta.get('last_access') else 'N/A',
            'last_modified': datetime.datetime.fromtimestamp(meta.get('last_modified', 0)).strftime('%Y-%m-%d %H:%M:%S') if meta.get('last_modified') else 'N/A',
            'access_list': access_list,
            'storage_id': meta.get('storage', {}).get('id', 'N/A')
        }

    def delete(self, filename, username):
        if filename not in self.metadata:
            raise Exception('file not found')
        meta = self.metadata[filename]
        if meta['owner'] != username:
            raise Exception('only owner can delete')
        storage = meta['storage']
        sconn = socket.socket()
        sconn.connect((storage['host'], storage['port']))
        send_json(sconn, {'action':'DELETE_FILE','filename':filename})
        recv_json(sconn)
        sconn.close()
        del self.metadata[filename]
        self._save()

if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument('--host', default='0.0.0.0')
    parser.add_argument('--port', type=int, default=8000)
    args = parser.parse_args()
    print('Starting NameServer on', args.host, args.port)
    ns = NameServer((args.host, args.port))
    try:
        ns.serve_forever()
    except KeyboardInterrupt:
        print('Shutting down')
        ns.shutdown()
