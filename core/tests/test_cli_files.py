"""Integration tests for the actual file CLI."""
import os
import pathlib
import random
import resource
import signal
import subprocess
import struct
import sys
import tempfile
import unittest

EXE=sys.argv.pop(1)
class FileCliTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(prefix='clab-cli-')
        self.root=pathlib.Path(self.tmp.name)
    def tearDown(self): self.tmp.cleanup()
    def cli(self,*args,code=0):
        proc=subprocess.run([EXE,*map(str,args)],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        self.assertEqual(proc.returncode,code,(args,proc.stdout,proc.stderr))
        self.assertNotIn(b'\x1b',proc.stdout)
        self.assertNotIn(b'\x1b',proc.stderr)
        return proc
    def test_roundtrip_and_golden(self):
        rng=random.Random(1337)
        for i,data in enumerate([b'',b'ABRACADABRA',bytes(range(256)),b'A'*4000,rng.randbytes(8192)]):
            original=self.root/f'input {i}'
            packed=self.root/f'archive {i}.huf'
            result=self.root/f'restored {i}'
            original.write_bytes(data)
            self.cli('--no-color','compress',original,packed)
            self.cli('verify',packed)
            inspected=self.cli('inspect',packed).stdout
            self.assertIn(b'Structural validation only',inspected)
            self.assertIn(b'Canonical codes:',inspected)
            self.cli('decompress',packed,result)
            self.assertEqual(result.read_bytes(),data)
            self.assertEqual(original.read_bytes(),data)
            if i==0:
                self.assertIn(b'Fixed header bytes: 28\nSymbol table bytes: 0\nTotal metadata bytes: 28\nPayload bytes: 0\n', inspected)
            if i==2:
                self.assertIn(b'Fixed header bytes: 28\nSymbol table bytes: 512\nTotal metadata bytes: 540\nPayload bytes: 256\n', inspected)
            if i==1:
                self.assertIn(b'Fixed header bytes: 28\nSymbol table bytes: 10\nTotal metadata bytes: 38\nPayload bytes: 3\n', inspected)
                self.assertEqual(packed.read_bytes().hex(),'4855463100000b00000000000000170000000000000005005f6be99a4101420343044404520269cf68')
    def test_existing_symlink_and_aliases(self):
        src=self.root/'source'; src.write_bytes(b'abc')
        dst=self.root/'target'; dst.write_bytes(b'keep')
        self.cli('compress',src,dst,code=5)
        self.assertEqual(dst.read_bytes(),b'keep')
        self.cli('compress',src,src,code=5)
        alias=self.root/'alias'; os.link(src,alias)
        self.cli('compress',src,alias,code=5)
        link=self.root/'link'; link.symlink_to(self.root/'missing')
        self.cli('compress',src,link,code=5)
        self.assertFalse((self.root/'missing').exists())
        self.assertEqual(list(self.root.glob('.compression-lab.*')),[])
        long_name=self.root/('x'*240)
        self.cli('compress',src,long_name)
        self.cli('verify',long_name)
    def test_corrupt_and_errors(self):
        src=self.root/'source'; src.write_bytes(b'ABRACADABRA')
        blob=self.root/'archive'; self.cli('compress',src,blob)
        raw=blob.read_bytes()
        for name,data in [('magic',b'X'+raw[1:]),('crc',raw[:24]+bytes([raw[24]^1])+raw[25:]),('short',raw[:-1]),('trailing',raw+b'X'),('payload',raw[:-1]+bytes([raw[-1]^2]))]:
            broken=self.root/name; broken.write_bytes(data)
            dest=self.root/(name+'-output')
            self.cli('verify',broken,code=3)
            self.cli('decompress',broken,dest,code=3)
            self.assertFalse(dest.exists())
        self.assertIn(b'not verified',self.cli('inspect',self.root/'crc').stdout)
        self.cli('verify',self.root/'missing',code=5)
        self.cli('compress',src,self.root/'missing-dir'/'x',code=5)
        self.cli('compress',code=2)
        self.cli('--no-color',code=2)
        self.cli('unknown',code=2)
        self.cli('compress','--help')
        self.assertEqual(list(self.root.glob('.compression-lab.*')),[])
    @unittest.skipUnless(os.path.exists('/dev/full'), 'requires /dev/full')
    def test_output_stream_failures(self):
        src=self.root/'source'; src.write_bytes(b'ABRACADABRA')
        packed=self.root/'packed'; restored=self.root/'restored'
        with open('/dev/full','wb') as full:
            def failed_stdout(*args, expected=5):
                proc=subprocess.run([EXE,*map(str,args)],stdout=full,stderr=subprocess.PIPE)
                self.assertEqual(proc.returncode,expected,(args,proc.stderr))
            failed_stdout('--help')
            failed_stdout('compress',src,packed)
            self.assertTrue(packed.exists())
            self.cli('verify',packed)
            failed_stdout('inspect',packed)
            failed_stdout('verify',packed)
            failed_stdout('decompress',packed,restored)
            self.assertEqual(restored.read_bytes(),src.read_bytes())
            failed_stdout('unknown',expected=2)
        with open('/dev/full','wb') as full:
            result=subprocess.run([EXE,'unknown'],stdout=subprocess.PIPE,stderr=full)
            self.assertEqual(result.returncode,2)
            bad=self.root/'bad'; bad.write_bytes(b'bad')
            result=subprocess.run([EXE,'verify',str(bad)],stdout=subprocess.PIPE,stderr=full)
            self.assertEqual(result.returncode,3)
            huge=self.root/'huge'
            with huge.open('wb') as f: f.truncate(10*1024*1024+1)
            result=subprocess.run([EXE,'compress',str(huge),str(self.root/'unused')],
                                  stdout=subprocess.PIPE,stderr=full)
            self.assertEqual(result.returncode,4)
        read_end, write_end = os.pipe()
        os.close(read_end)
        try:
            result=subprocess.run([EXE,'--help'],stdout=write_end,stderr=subprocess.PIPE)
            self.assertEqual(result.returncode,5)
        finally:
            os.close(write_end)
        self.assertEqual(list(self.root.glob('.compression-lab.*')),[])
    def test_write_failure_cleans_up(self):
        src=self.root/'source'; src.write_bytes(b'ABRACADABRA')
        dst=self.root/'limited.huf'
        def limit_file():
            resource.setrlimit(resource.RLIMIT_FSIZE, (10,10))
            signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
        proc=subprocess.run([EXE,'compress',str(src),str(dst)],stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE,preexec_fn=limit_file)
        self.assertEqual(proc.returncode,5,(proc.stdout,proc.stderr))
        self.assertFalse(dst.exists())
        self.assertEqual(list(self.root.glob('.compression-lab.*')),[])
    def test_concurrent_publication(self):
        src=self.root/'source'; src.write_bytes(b'ABRACADABRA'*1000)
        dst=self.root/'race.huf'
        a=subprocess.Popen([EXE,'compress',str(src),str(dst)],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        b=subprocess.Popen([EXE,'compress',str(src),str(dst)],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        a.communicate(); b.communicate()
        self.assertEqual(sorted((a.returncode,b.returncode)),[0,5])
        self.cli('verify',dst)
        self.assertEqual(list(self.root.glob('.compression-lab.*')),[])
    def test_exact_input_limit(self):
        src=self.root/'limit'
        with src.open('wb') as f: f.truncate(10*1024*1024)
        dst=self.root/'limit.huf'
        self.cli('compress',src,dst)
        self.cli('verify',dst)
    def test_limits_and_nonregular(self):
        huge=self.root/'huge'
        with huge.open('wb') as f: f.truncate(10*1024*1024+1)
        self.cli('compress',huge,self.root/'x',code=4)
        with huge.open('wb') as f: f.truncate(10*1024*1024+541)
        self.cli('inspect',huge,code=4)
        alphabet=bytes(x for i in range(256) for x in (i,8))
        with huge.open('wb') as f:
            f.write(struct.pack('<4sBBQQHI',b'HUF1',0,0,10*1024*1024,80*1024*1024,256,0))
            f.write(alphabet)
            f.truncate(10*1024*1024+540)
        self.cli('inspect',huge)
        cap=64*1024*1024
        with huge.open('wb') as f:
            f.write(struct.pack('<4sBBQQHI',b'HUF1',0,0,cap,cap,1,0)+b'A\x01')
            f.truncate(30+cap//8)
        self.cli('inspect',huge)
        declared=struct.pack('<4sBBQQHI',b'HUF1',0,0,cap+1,cap+1,1,0)+b'A\x01'
        huge.write_bytes(declared)
        self.cli('verify',huge,code=4)
        self.cli('verify',self.root,code=5)
        fifo=self.root/'fifo'; os.mkfifo(fifo)
        self.cli('verify',fifo,code=5)

if __name__=='__main__': unittest.main()
