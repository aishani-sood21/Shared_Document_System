#!/usr/bin/env python3
"""
Concurrency test suite for Docs++ system.
Tests sentence-level locking, concurrent writes, and race conditions.
"""
import sys
import time
import socket
from multiprocessing import Process
from src.common import send_json, recv_json
from src.client import ns_request

def test_sentence_lock_exclusivity():
    """Test that two clients cannot lock the same sentence simultaneously."""
    print("\n=== Test: Sentence Lock Exclusivity ===")
    
    # Create file
    ns_request({'action':'CREATE','username':'alice','filename':'lock_test.txt'})
    
    # Client A locks sentence 0
    ns_request({'action':'CHECK_WRITE_ACCESS','filename':'lock_test.txt','username':'alice'})
    loc = ns_request({'action':'GET_LOCATION','filename':'lock_test.txt','username':'alice'})
    storage = loc['storage']
    
    # Client A connection
    s1 = socket.socket()
    s1.connect((storage['host'], storage['port']))
    send_json(s1, {'action':'LOCK_SENTENCE','filename':'lock_test.txt','sentence':0,'username':'alice'})
    r1 = recv_json(s1)
    print(f"Client A lock attempt: {r1}")
    
    if r1.get('status') != 'ok':
        print("❌ FAIL: Client A should acquire lock")
        s1.close()
        return False
    
    # Client B tries to lock same sentence
    s2 = socket.socket()
    s2.connect((storage['host'], storage['port']))
    send_json(s2, {'action':'LOCK_SENTENCE','filename':'lock_test.txt','sentence':0,'username':'bob'})
    r2 = recv_json(s2)
    print(f"Client B lock attempt (should fail): {r2}")
    
    if r2.get('status') == 'ok':
        print("❌ FAIL: Client B should NOT acquire lock")
        s1.close()
        s2.close()
        return False
    
    # Client A unlocks
    send_json(s1, {'action':'UNLOCK_SENTENCE','filename':'lock_test.txt','sentence':0,'username':'alice'})
    recv_json(s1)
    s1.close()
    
    # Now Client B should be able to lock
    s3 = socket.socket()
    s3.connect((storage['host'], storage['port']))
    send_json(s3, {'action':'LOCK_SENTENCE','filename':'lock_test.txt','sentence':0,'username':'bob'})
    r3 = recv_json(s3)
    print(f"Client B lock attempt after A unlocks: {r3}")
    
    if r3.get('status') != 'ok':
        print("❌ FAIL: Client B should acquire lock after A releases")
        s2.close()
        s3.close()
        return False
    
    send_json(s3, {'action':'UNLOCK_SENTENCE','filename':'lock_test.txt','sentence':0,'username':'bob'})
    recv_json(s3)
    s2.close()
    s3.close()
    
    print("✅ PASS: Sentence lock exclusivity works correctly")
    return True

def test_concurrent_different_sentences():
    """Test that two clients can write to different sentences simultaneously."""
    print("\n=== Test: Concurrent Writes to Different Sentences ===")
    
    # Create file with 2 sentences
    ns_request({'action':'CREATE','username':'alice','filename':'concurrent_test.txt'})
    # Grant bob write access
    ns_request({'action':'ADDACCESS','username':'alice','filename':'concurrent_test.txt','target':'bob','mode':'W'})
    loc = ns_request({'action':'GET_LOCATION','filename':'concurrent_test.txt','username':'alice'})
    storage = loc['storage']
    
    # Initialize with 2 sentences
    s = socket.socket()
    s.connect((storage['host'], storage['port']))
    send_json(s, {'action':'LOCK_SENTENCE','filename':'concurrent_test.txt','sentence':0,'username':'alice'})
    recv_json(s)
    send_json(s, {'action':'UPDATE_WORD','filename':'concurrent_test.txt','sentence':0,'word_index':0,'content':'First.'})
    recv_json(s)
    send_json(s, {'action':'UNLOCK_SENTENCE','filename':'concurrent_test.txt','sentence':0,'username':'alice'})
    recv_json(s)
    
    send_json(s, {'action':'LOCK_SENTENCE','filename':'concurrent_test.txt','sentence':1,'username':'alice'})
    recv_json(s)
    send_json(s, {'action':'UPDATE_WORD','filename':'concurrent_test.txt','sentence':1,'word_index':0,'content':'Second.'})
    recv_json(s)
    send_json(s, {'action':'UNLOCK_SENTENCE','filename':'concurrent_test.txt','sentence':1,'username':'alice'})
    recv_json(s)
    s.close()
    
    # Now test concurrent writes
    def write_sentence_0():
        loc = ns_request({'action':'GET_LOCATION','filename':'concurrent_test.txt','username':'alice'})
        storage = loc['storage']
        s = socket.socket()
        s.connect((storage['host'], storage['port']))
        send_json(s, {'action':'LOCK_SENTENCE','filename':'concurrent_test.txt','sentence':0,'username':'alice'})
        r = recv_json(s)
        if r.get('status') == 'ok':
            time.sleep(0.2)  # Hold lock
            send_json(s, {'action':'UPDATE_WORD','filename':'concurrent_test.txt','sentence':0,'word_index':0,'content':'Updated1.'})
            recv_json(s)
            send_json(s, {'action':'UNLOCK_SENTENCE','filename':'concurrent_test.txt','sentence':0,'username':'alice'})
            recv_json(s)
        s.close()
    
    def write_sentence_1():
        time.sleep(0.05)  # Start slightly after
        loc = ns_request({'action':'GET_LOCATION','filename':'concurrent_test.txt','username':'bob'})
        storage = loc['storage']
        s = socket.socket()
        s.connect((storage['host'], storage['port']))
        send_json(s, {'action':'LOCK_SENTENCE','filename':'concurrent_test.txt','sentence':1,'username':'bob'})
        r = recv_json(s)
        if r.get('status') == 'ok':
            send_json(s, {'action':'UPDATE_WORD','filename':'concurrent_test.txt','sentence':1,'word_index':0,'content':'Updated2.'})
            recv_json(s)
            send_json(s, {'action':'UNLOCK_SENTENCE','filename':'concurrent_test.txt','sentence':1,'username':'bob'})
            recv_json(s)
        s.close()
    
    p1 = Process(target=write_sentence_0)
    p2 = Process(target=write_sentence_1)
    
    p1.start()
    p2.start()
    p1.join()
    p2.join()
    
    # Verify both writes succeeded
    s = socket.socket()
    s.connect((storage['host'], storage['port']))
    send_json(s, {'action':'READ','filename':'concurrent_test.txt'})
    r = recv_json(s)
    s.close()
    
    content = r.get('content', '')
    print(f"Final content: '{content}'")
    
    if 'Updated1.' in content and 'Updated2.' in content:
        print("✅ PASS: Concurrent writes to different sentences work")
        return True
    else:
        print("❌ FAIL: Both updates should be present")
        return False

def test_edge_case_parsing():
    """Test edge cases in sentence parsing (e.g., mid-word delimiters)."""
    print("\n=== Test: Edge Case Parsing (e.g.) ===")
    
    ns_request({'action':'CREATE','username':'alice','filename':'edge_test.txt'})
    loc = ns_request({'action':'GET_LOCATION','filename':'edge_test.txt','username':'alice'})
    storage = loc['storage']
    
    s = socket.socket()
    s.connect((storage['host'], storage['port']))
    
    # Lock sentence 0 and write words with mid-word delimiter
    send_json(s, {'action':'LOCK_SENTENCE','filename':'edge_test.txt','sentence':0,'username':'alice'})
    recv_json(s)
    
    words = ['This', 'is', 'e.g.', 'a', 'test.']
    for i, word in enumerate(words):
        send_json(s, {'action':'UPDATE_WORD','filename':'edge_test.txt','sentence':0,'word_index':i,'content':word})
        recv_json(s)
    
    send_json(s, {'action':'UNLOCK_SENTENCE','filename':'edge_test.txt','sentence':0,'username':'alice'})
    recv_json(s)
    
    # Read back
    send_json(s, {'action':'READ','filename':'edge_test.txt'})
    r = recv_json(s)
    s.close()
    
    content = r.get('content', '')
    expected = 'This is e.g. a test.'
    
    print(f"Content: '{content}'")
    print(f"Expected: '{expected}'")
    
    if content == expected:
        print("✅ PASS: Edge case parsing (e.g.) works correctly")
        return True
    else:
        print(f"❌ FAIL: Content mismatch")
        return False

def test_no_space_delimiter():
    """Test edge case: delimiter with no space after (Word!AnotherWord?)"""
    print("\n=== Test: No Space After Delimiter ===")
    
    ns_request({'action':'CREATE','username':'alice','filename':'nospace_test.txt'})
    loc = ns_request({'action':'GET_LOCATION','filename':'nospace_test.txt','username':'alice'})
    storage = loc['storage']
    
    s = socket.socket()
    s.connect((storage['host'], storage['port']))
    
    send_json(s, {'action':'LOCK_SENTENCE','filename':'nospace_test.txt','sentence':0,'username':'alice'})
    recv_json(s)
    send_json(s, {'action':'UPDATE_WORD','filename':'nospace_test.txt','sentence':0,'word_index':0,'content':'Word!AnotherWord?'})
    recv_json(s)
    send_json(s, {'action':'UNLOCK_SENTENCE','filename':'nospace_test.txt','sentence':0,'username':'alice'})
    recv_json(s)
    
    send_json(s, {'action':'READ','filename':'nospace_test.txt'})
    r = recv_json(s)
    s.close()
    
    content = r.get('content', '')
    expected = 'Word!AnotherWord?'
    
    print(f"Content: '{content}'")
    print(f"Expected: '{expected}'")
    
    if content == expected:
        print("✅ PASS: No-space delimiter works correctly")
        return True
    else:
        print(f"❌ FAIL: Content mismatch")
        return False

def test_undo_cross_user():
    """Test that undo is file-specific, not user-specific."""
    print("\n=== Test: Cross-User Undo ===")
    
    ns_request({'action':'CREATE','username':'alice','filename':'undo_test.txt'})
    ns_request({'action':'ADDACCESS','username':'alice','filename':'undo_test.txt','target':'bob','mode':'W'})
    
    loc = ns_request({'action':'GET_LOCATION','filename':'undo_test.txt','username':'alice'})
    storage = loc['storage']
    
    # Alice writes
    s = socket.socket()
    s.connect((storage['host'], storage['port']))
    send_json(s, {'action':'LOCK_SENTENCE','filename':'undo_test.txt','sentence':0,'username':'alice'})
    recv_json(s)
    send_json(s, {'action':'UPDATE_WORD','filename':'undo_test.txt','sentence':0,'word_index':0,'content':'Alice'})
    recv_json(s)
    send_json(s, {'action':'UPDATE_WORD','filename':'undo_test.txt','sentence':0,'word_index':1,'content':'wrote'})
    recv_json(s)
    send_json(s, {'action':'UPDATE_WORD','filename':'undo_test.txt','sentence':0,'word_index':2,'content':'this.'})
    recv_json(s)
    send_json(s, {'action':'UNLOCK_SENTENCE','filename':'undo_test.txt','sentence':0,'username':'alice'})
    recv_json(s)
    s.close()
    
    # Bob undoes Alice's change
    s = socket.socket()
    s.connect((storage['host'], storage['port']))
    send_json(s, {'action':'UNDO','filename':'undo_test.txt'})
    r = recv_json(s)
    s.close()
    
    if r.get('status') != 'ok':
        print(f"❌ FAIL: Bob should be able to undo Alice's change: {r}")
        return False
    
    # Read to verify
    s = socket.socket()
    s.connect((storage['host'], storage['port']))
    send_json(s, {'action':'READ','filename':'undo_test.txt'})
    r = recv_json(s)
    s.close()
    
    content = r.get('content', '')
    print(f"Content after undo: '{content}'")
    
    if content == '':
        print("✅ PASS: Cross-user undo works")
        return True
    else:
        print("❌ FAIL: File should be empty after undo")
        return False

if __name__ == '__main__':
    results = []
    
    results.append(('Sentence Lock Exclusivity', test_sentence_lock_exclusivity()))
    results.append(('Concurrent Different Sentences', test_concurrent_different_sentences()))
    results.append(('Edge Case Parsing (e.g.)', test_edge_case_parsing()))
    results.append(('No Space Delimiter', test_no_space_delimiter()))
    results.append(('Cross-User Undo', test_undo_cross_user()))
    
    print("\n" + "="*60)
    print("CONCURRENCY TEST RESULTS")
    print("="*60)
    
    passed = sum(1 for _, result in results if result)
    total = len(results)
    
    for name, result in results:
        status = "✅ PASS" if result else "❌ FAIL"
        print(f"{status}: {name}")
    
    print(f"\nTotal: {passed}/{total} tests passed")
    
    if passed == total:
        print("\n🎉 All concurrency tests passed!")
        sys.exit(0)
    else:
        print(f"\n⚠️  {total - passed} test(s) failed")
        sys.exit(1)
