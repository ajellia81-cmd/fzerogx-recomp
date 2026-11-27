"""Check private-input authentication, minimum inventory and pinned core checks."""
import hashlib
import importlib.util
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

root = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('build_inputs',root/'ios/build_inputs.py')
inputs = importlib.util.module_from_spec(spec)
spec.loader.exec_module(inputs)


class PrivateInputs(unittest.TestCase):
    def test_roundtrip_and_rejection(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(os.environ,{'FZGX_BUILD_INPUT_KEY':'synthetic-test-passphrase-only-1234'}):
            tmp=Path(tmp);source=tmp/'source';source.mkdir()
            files={name:('synthetic '+name).encode() for name in inputs.NAMES}
            for name,data in files.items():
                (source/name).write_bytes(data)
            original=tmp/'original';original.write_bytes(b'synthetic original executable')
            with patch.object(inputs,'DOL_SHA1',hashlib.sha1(original.read_bytes()).hexdigest()):
                sealed=tmp/'sealed'
                inputs.pack(source,sealed,'0'*40,original)
                inputs.restore(sealed,tmp/'restored','0'*40)
                self.assertEqual({p.name:p.read_bytes() for p in (tmp/'restored').iterdir()},files)
                with self.assertRaises(ValueError):
                    inputs.restore(sealed,tmp/'wrong-core','1'*40)
                self.assertFalse((tmp/'wrong-core').exists())
                with patch.dict(os.environ,{'FZGX_BUILD_INPUT_KEY':'wrong-private-passphrase-123456'}):
                    with self.assertRaises(ValueError):
                        inputs.restore(sealed,tmp/'wrong-key','0'*40)
                self.assertFalse((tmp/'wrong-key').exists())
                tampered=bytearray(sealed.read_bytes());tampered[60]^=1;sealed.write_bytes(tampered)
                with self.assertRaises(ValueError):
                    inputs.restore(sealed,tmp/'tampered','0'*40)
                self.assertFalse((tmp/'tampered').exists())


if __name__=='__main__':
    unittest.main()
