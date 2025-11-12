import socket
import sys
import time
from src.common import send_json, recv_json

NAMESERVER_HOST = '127.0.0.1'
NAMESERVER_PORT = 8000

def ns_request(msg):
    s = socket.socket()
    s.connect((NAMESERVER_HOST, NAMESERVER_PORT))
    send_json(s, msg)
    resp = recv_json(s)
    s.close()
    return resp

def view(username, flags=''):
    resp = ns_request({'action':'VIEW','username':username,'flags':flags})
    return resp

def list_users(username):
    return ns_request({'action':'LIST_USERS'})

def create(username, filename):
    return ns_request({'action':'CREATE','username':username,'filename':filename})

def read(username, filename):
    loc = ns_request({'action':'GET_LOCATION','filename':filename,'username':username})
    if loc.get('status') != 'ok':
        return loc
    s = socket.socket()
    storage = loc['storage']
    s.connect((storage['host'], storage['port']))
    send_json(s, {'action':'READ','filename':filename})
    r = recv_json(s)
    s.close()
    return r

def write_interactive(username, filename, sentence):
    # Check write access first
    loc = ns_request({'action':'CHECK_WRITE_ACCESS','filename':filename,'username':username})
    if loc.get('status') != 'ok':
        print('Error:', loc)
        return
    storage = loc['storage']
    s = socket.socket()
    s.connect((storage['host'], storage['port']))
    # lock sentence
    send_json(s, {'action':'LOCK_SENTENCE','filename':filename,'sentence':sentence,'username':username})
    r = recv_json(s)
    if r.get('status') != 'ok':
        print('Could not lock sentence:', r)
        s.close()
        return
    print('Locked sentence. Enter updates, one per line: "<word_index> <content>". End with ETIRW')
    try:
        while True:
            line = sys.stdin.readline()
            if not line:
                break
            line = line.strip()
            if line == 'ETIRW':
                send_json(s, {'action':'UNLOCK_SENTENCE','filename':filename,'sentence':sentence,'username':username})
                recv_json(s)
                print('Unlocked and update complete')
                break
            parts = line.split(' ',1)
            if len(parts) != 2:
                print('bad input')
                continue
            word_index = int(parts[0])
            content = parts[1]
            send_json(s, {'action':'UPDATE_WORD','filename':filename,'sentence':sentence,'word_index':word_index,'content':content})
            upd_resp = recv_json(s)
            if upd_resp and upd_resp.get('status') != 'ok':
                print('Update error:', upd_resp)
    finally:
        s.close()
        # Update stats in nameserver
        ns_request({'action':'UPDATE_FILE_STATS','filename':filename,'word_count':0,'char_count':0})

def undo(username, filename):
    # Check write access
    loc = ns_request({'action':'CHECK_WRITE_ACCESS','filename':filename,'username':username})
    if loc.get('status') != 'ok':
        return loc
    storage = loc['storage']
    s = socket.socket()
    s.connect((storage['host'], storage['port']))
    send_json(s, {'action':'UNDO','filename':filename})
    r = recv_json(s)
    s.close()
    return r

def info(username, filename):
    resp = ns_request({'action':'INFO','filename':filename,'username':username})
    return resp

def delete(username, filename):
    return ns_request({'action':'DELETE','username':username,'filename':filename})

def stream(username, filename):
    loc = ns_request({'action':'GET_LOCATION','filename':filename,'username':username})
    if loc.get('status') != 'ok':
        print('Error:', loc)
        return
    storage = loc['storage']
    s = socket.socket()
    try:
        s.connect((storage['host'], storage['port']))
    except Exception as e:
        print(f'Error: Cannot connect to storage server: {e}')
        return
    send_json(s, {'action':'STREAM','filename':filename})
    try:
        while True:
            r = recv_json(s)
            if not r:
                print('\nError: Storage server disconnected during streaming')
                break
            if r.get('done'):
                break
            w = r.get('word')
            if w:
                print(w, end=' ', flush=True)
    except Exception as e:
        print(f'\nError during streaming: {e}')
    finally:
        print('\nstream ended')
        s.close()

def addaccess(username, filename, target, mode):
    return ns_request({'action':'ADDACCESS','username':username,'filename':filename,'target':target,'mode':mode})

def remaccess(username, filename, target):
    return ns_request({'action':'REMACCESS','username':username,'filename':filename,'target':target})

def exec_file(username, filename):
    # Execute on nameserver
    r = ns_request({'action':'GET_FILE_FOR_EXEC','filename':filename,'username':username})
    if r.get('status') != 'ok':
        return r
    # Display stdout and stderr
    return {'status':'ok','stdout':r.get('stdout',''),'stderr':r.get('stderr',''),'returncode':r.get('returncode',0)}

def main():
    if len(sys.argv) < 3:
        print('Usage: client.py <username> <COMMAND> [args...]')
        sys.exit(1)
    username = sys.argv[1]
    cmd = sys.argv[2].upper()
    if cmd == 'VIEW':
        flags = ''
        if len(sys.argv) > 3:
            flags = sys.argv[3]
        result = view(username, flags)
        if result.get('status') == 'ok':
            files = result.get('files', [])
            if not files:
                print("No files found")
            elif '-l' in flags:
                # Detailed listing
                print(f"{'Filename':<20} {'Owner':<10} {'Words':<8} {'Chars':<8} {'Last Modified':<20}")
                print("-" * 80)
                for f in files:
                    print(f"{f.get('filename',''):<20} {f.get('owner',''):<10} {f.get('word_count',0):<8} {f.get('char_count',0):<8} {f.get('last_modified','N/A'):<20}")
            else:
                # Simple listing
                for f in files:
                    print(f.get('filename'))
        else:
            print(result)
    elif cmd == 'LIST':
        result = list_users(username)
        if result.get('status') == 'ok':
            users = result.get('users', [])
            print("Users in the system:")
            for u in users:
                print(f"  - {u}")
        else:
            print(result)
    elif cmd == 'CREATE':
        filename = sys.argv[3]
        result = create(username, filename)
        if result.get('status') == 'ok':
            print(f"File '{filename}' created successfully")
        else:
            print('Error:', result.get('reason', 'unknown'))
    elif cmd == 'READ':
        filename = sys.argv[3]
        result = read(username, filename)
        if result.get('status') == 'ok':
            print(result.get('content', ''))
        else:
            print('Error:', result.get('reason', 'unknown'))
    elif cmd == 'WRITE':
        filename = sys.argv[3]
        sentence = int(sys.argv[4])
        write_interactive(username, filename, sentence)
    elif cmd == 'UNDO':
        filename = sys.argv[3]
        result = undo(username, filename)
        if result.get('status') == 'ok':
            print(f"Undo successful for '{filename}'")
        else:
            print('Error:', result.get('reason', 'unknown'))
    elif cmd == 'INFO':
        filename = sys.argv[3]
        result = info(username, filename)
        if result.get('status') == 'ok':
            info_data = result.get('info', {})
            print(f"File: {info_data.get('filename')}")
            print(f"Owner: {info_data.get('owner')}")
            print(f"Word Count: {info_data.get('word_count')}")
            print(f"Character Count: {info_data.get('char_count')}")
            print(f"Last Access: {info_data.get('last_access')}")
            print(f"Last Modified: {info_data.get('last_modified')}")
            print(f"Access List: {', '.join(info_data.get('access_list', []))}")
            print(f"Storage ID: {info_data.get('storage_id')}")
        else:
            print(result)
    elif cmd == 'DELETE':
        filename = sys.argv[3]
        result = delete(username, filename)
        if result.get('status') == 'ok':
            print(f"File '{filename}' deleted successfully")
        else:
            print('Error:', result.get('reason', 'unknown'))
    elif cmd == 'STREAM':
        filename = sys.argv[3]
        stream(username, filename)
    elif cmd == 'ADDACCESS':
        mode = sys.argv[3]  # -R or -W
        filename = sys.argv[4]
        target = sys.argv[5]
        m = 'R' if mode == '-R' else 'W'
        result = addaccess(username, filename, target, m)
        if result.get('status') == 'ok':
            access_type = 'read' if m == 'R' else 'read/write'
            print(f"Granted {access_type} access to '{target}' for file '{filename}'")
        else:
            print('Error:', result.get('reason', 'unknown'))
    elif cmd == 'REMACCESS':
        filename = sys.argv[3]
        target = sys.argv[4]
        result = remaccess(username, filename, target)
        if result.get('status') == 'ok':
            print(f"Removed access for '{target}' from file '{filename}'")
        else:
            print('Error:', result.get('reason', 'unknown'))
    elif cmd == 'EXEC':
        filename = sys.argv[3]
        result = exec_file(username, filename)
        if result.get('status') == 'ok':
            print("=== STDOUT ===")
            print(result.get('stdout', ''))
            if result.get('stderr'):
                print("=== STDERR ===")
                print(result.get('stderr', ''))
            print(f"=== Exit Code: {result.get('returncode', 0)} ===")
        else:
            print('Error:', result)
    else:
        print('unknown command')

if __name__ == '__main__':
    main()
