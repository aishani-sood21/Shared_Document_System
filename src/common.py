import json
import socket

BUFFER_SIZE = 4096

def send_json(conn: socket.socket, obj: dict):
    data = json.dumps(obj, separators=(',', ':')) + '\n'
    conn.sendall(data.encode('utf-8'))

def recv_json(conn: socket.socket):
    # Read until newline
    buf = b''
    while True:
        chunk = conn.recv(1024)
        if not chunk:
            if not buf:
                return None
            break
        buf += chunk
        if b'\n' in chunk:
            break
    try:
        text = buf.decode('utf-8')
        text = text.split('\n',1)[0]
        return json.loads(text)
    except Exception:
        return None

def split_sentences(text: str):
    # Split on every ., !, or ? — each is a sentence delimiter per spec.
    # Each sentence INCLUDES its delimiter
    # We need to preserve spacing information
    sentences = []
    cur = ''
    for ch in text:
        cur += ch
        if ch in '.!?':
            sentences.append(cur)
            cur = ''
    if cur.strip():
        # If trailing text without explicit delimiter, treat as sentence
        sentences.append(cur)
    return sentences

def join_sentences(sentences):
    # Join sentences preserving original spacing
    # Don't add extra spaces - sentences already have their spacing
    result = ''
    for s in sentences:
        if s:
            result += s
    return result
