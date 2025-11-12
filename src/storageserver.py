import socketserver
import threading
import os
import json
import socket
import time
from src.common import send_json, recv_json, split_sentences, join_sentences

DATA_DIR = 'data'
HISTORY_DIR = 'history'

class StorageHandler(socketserver.BaseRequestHandler):
    def handle(self):
        # Handle multiple requests on same connection
        while True:
            msg = recv_json(self.request)
            if not msg:
                break
            action = msg.get('action')
            ss = self.server
            try:
                if action == 'CREATE_FILE':
                    filename = msg.get('filename')
                    ss.create_file(filename)
                    send_json(self.request, {'status':'ok'})

                elif action == 'DELETE_FILE':
                    filename = msg.get('filename')
                    ss.delete_file(filename)
                    send_json(self.request, {'status':'ok'})

                elif action == 'GET_CONTENT':
                    filename = msg.get('filename')
                    content = ss.read_file(filename)
                    send_json(self.request, {'status':'ok','content':content})

                elif action == 'READ':
                    filename = msg.get('filename')
                    content = ss.read_file(filename)
                    send_json(self.request, {'status':'ok','content':content})

                elif action == 'LOCK_SENTENCE':
                    filename = msg.get('filename')
                    sent = msg.get('sentence')
                    user = msg.get('username')
                    ok = ss.lock_sentence(filename, sent, user)
                    send_json(self.request, {'status':'ok' if ok else 'locked'})

                elif action == 'UNLOCK_SENTENCE':
                    filename = msg.get('filename')
                    sent = msg.get('sentence')
                    user = msg.get('username')
                    ss.unlock_sentence(filename, sent, user)
                    send_json(self.request, {'status':'ok'})

                elif action == 'UPDATE_WORD':
                    filename = msg.get('filename')
                    sent = msg.get('sentence')
                    word_index = msg.get('word_index')
                    content = msg.get('content')
                    ss.update_word(filename, sent, word_index, content)
                    send_json(self.request, {'status':'ok'})

                elif action == 'UNDO':
                    filename = msg.get('filename')
                    ss.undo(filename)
                    send_json(self.request, {'status':'ok'})

                elif action == 'STREAM':
                    filename = msg.get('filename')
                    # stream words one by one
                    for w in ss.stream_words(filename):
                        send_json(self.request, {'word':w})
                        time.sleep(0.1)
                    # final marker
                    send_json(self.request, {'done':True})

                elif action == 'INFO':
                    filename = msg.get('filename')
                    info = ss.info(filename)
                    send_json(self.request, {'status':'ok','info':info})

                else:
                    send_json(self.request, {'status':'error','reason':'unknown action'})
            except Exception as e:
                send_json(self.request, {'status':'error','reason':str(e)})

class StorageServer(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    def __init__(self, addr, nameserver_host='127.0.0.1', nameserver_port=8000):
        super().__init__(addr, StorageHandler)
        self.data_dir = DATA_DIR
        self.history_dir = HISTORY_DIR
        os.makedirs(self.data_dir, exist_ok=True)
        os.makedirs(self.history_dir, exist_ok=True)
        self.locks = {}  # filename -> {sentence: username}
        self.undo_stack = {}  # filename -> [contents]
        self.pending_edits = {}  # filename -> {sentence: {"words": [...], "leading": bool}}
        self.nameserver_host = nameserver_host
        self.nameserver_port = nameserver_port

    def register(self):
        s = socket.socket()
        s.connect((self.nameserver_host, self.nameserver_port))
        send_json(s, {'action':'REGISTER_STORAGE','host':self.server_address[0],'port':self.server_address[1]})
        resp = recv_json(s)
        s.close()
        return resp

    def path_for(self, filename):
        return os.path.join(self.data_dir, filename)

    def create_file(self, filename):
        p = self.path_for(filename)
        if os.path.exists(p):
            raise Exception('file exists')
        with open(p,'w') as f:
            f.write('')
        self.undo_stack[filename] = []

    def delete_file(self, filename):
        p = self.path_for(filename)
        if os.path.exists(p):
            os.remove(p)
        if filename in self.undo_stack:
            del self.undo_stack[filename]

    def read_file(self, filename):
        p = self.path_for(filename)
        if not os.path.exists(p):
            raise Exception('not found')
        with open(p,'r') as f:
            return f.read()

    def lock_sentence(self, filename, sent_index, username):
        self.locks.setdefault(filename, {})
        if self.locks[filename].get(sent_index) is None:
            self.locks[filename][sent_index] = username
            # Initialize pending edit buffer for this lock
            self.pending_edits.setdefault(filename, {})
            # Read current file and extract the sentence text
            try:
                text = self.read_file(filename)
            except Exception:
                text = ''
            sents = split_sentences(text) if text.strip() else []
            if not sents:
                sents = ['']
            while sent_index >= len(sents):
                sents.append('')
            sentence = sents[sent_index]
            has_leading = sentence.startswith(' ')
            sentence_trimmed = sentence.lstrip()
            # Words in the locked sentence are split by spaces (preserve punctuation within words)
            words = sentence_trimmed.split() if sentence_trimmed else []
            self.pending_edits[filename][sent_index] = {"words": words, "leading": has_leading}
            return True
        return False

    def unlock_sentence(self, filename, sent_index, username):
        if filename in self.locks and self.locks[filename].get(sent_index) == username:
            del self.locks[filename][sent_index]
            # Commit pending edit if present
            if filename in self.pending_edits and sent_index in self.pending_edits[filename]:
                pending = self.pending_edits[filename].pop(sent_index)
                # Read current file and replace the sentence with pending content
                p = self.path_for(filename)
                text = ''
                if os.path.exists(p):
                    with open(p, 'r') as f:
                        text = f.read()
                sents = split_sentences(text) if text.strip() else []
                if not sents:
                    sents = ['']
                while sent_index >= len(sents):
                    sents.append('')
                # Reconstruct sentence
                words = pending.get('words', [])
                leading = pending.get('leading', False)
                reconstructed = ' '.join(words)
                if leading and reconstructed:
                    reconstructed = ' ' + reconstructed
                # Save undo (one undo entry per commit)
                self.undo_stack.setdefault(filename, []).append(text)
                sents[sent_index] = reconstructed
                newtext = join_sentences(sents)
                # debug log
                try:
                    with open('/tmp/ss_debug.log','a') as dbg:
                        dbg.write(f"COMMIT {filename} sent={sent_index}\n")
                        dbg.write(f"  pending words={words}\n")
                        dbg.write(f"  leading={leading}\n")
                        dbg.write(f"  file_before='''{text}'''\n")
                        dbg.write(f"  sents_before={sents}\n")
                        dbg.write(f"  newtext='''{newtext}'''\n")
                except Exception:
                    pass
                with open(p, 'w') as f:
                    f.write(newtext)

    def update_word(self, filename, sent_index, word_index, content):
        # UPDATE A PENDING LOCKED SENTENCE BUFFER
        # Ensure the sentence is currently locked and has a pending buffer
        if filename not in self.pending_edits or sent_index not in self.pending_edits[filename]:
            raise Exception('sentence not locked')
        pending = self.pending_edits[filename][sent_index]
        words = pending.get('words', [])
        # Expand words list if needed
        while word_index >= len(words):
            words.append('')
        words[word_index] = content
        pending['words'] = words
        # Do not write to file until unlock (commit)
        return
        
        # Update metadata in nameserver
        word_count = len(newtext.split())
        char_count = len(newtext)
        try:
            ns_sock = socket.socket()
            ns_sock.connect((self.nameserver_host, self.nameserver_port))
            send_json(ns_sock, {'action':'UPDATE_FILE_STATS','filename':filename,'word_count':word_count,'char_count':char_count})
            recv_json(ns_sock)
            ns_sock.close()
        except:
            pass  # nameserver update is best-effort

    def undo(self, filename):
        p = self.path_for(filename)
        stack = self.undo_stack.get(filename, [])
        if not stack:
            raise Exception('no undo available')
        prev = stack.pop()
        with open(p,'w') as f:
            f.write(prev)
        
        # Update metadata in nameserver
        word_count = len(prev.split())
        char_count = len(prev)
        try:
            ns_sock = socket.socket()
            ns_sock.connect((self.nameserver_host, self.nameserver_port))
            send_json(ns_sock, {'action':'UPDATE_FILE_STATS','filename':filename,'word_count':word_count,'char_count':char_count})
            recv_json(ns_sock)
            ns_sock.close()
        except:
            pass  # nameserver update is best-effort

    def stream_words(self, filename):
        text = self.read_file(filename)
        words = []
        for w in text.split():
            words.append(w)
        return words

    def info(self, filename):
        p = self.path_for(filename)
        if not os.path.exists(p):
            raise Exception('not found')
        with open(p,'r') as f:
            txt = f.read()
        return {'size': os.path.getsize(p), 'word_count': len(txt.split()), 'char_count': len(txt), 'exists': True}

if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument('--host', default='0.0.0.0')
    parser.add_argument('--port', type=int, default=9000)
    parser.add_argument('--ns-host', default='127.0.0.1')
    parser.add_argument('--ns-port', type=int, default=8000)
    args = parser.parse_args()
    ss = StorageServer((args.host, args.port), nameserver_host=args.ns_host, nameserver_port=args.ns_port)
    reg = ss.register()
    print('Registered storage:', reg)
    try:
        ss.serve_forever()
    except KeyboardInterrupt:
        ss.shutdown()
