"""Authenticated, encrypted minimum recompilation inputs; never a disc or save."""
import argparse
import hashlib
import hmac
import io
import json
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile

MAGIC = b'FZGXBI01'
NAMES = ('main_rels.dol', 'main_rels.dol.rels', 'main_rels.dol.relocs', 'main_rels.dol.syms')
DOL_SHA1 = '421c88106697d3275a3fc26fb7a01bf6d816b271'
MAX_FILE = 32 * 1024 * 1024


def secret():
    # The existing private random share ID is retained only as an encryption
    # passphrase. Resolving/downloading that share is never part of restoration.
    value = os.environ.get('FZGX_BUILD_INPUT_KEY') or os.environ.get('ICLOUD_SOURCE_ID')
    if not value or len(value) < 16 or '\n' in value:
        raise ValueError('Private build-input passphrase is unavailable')
    return value.encode()


def crypt(source, destination, decrypt=False):
    command = [os.environ.get('OPENSSL', 'openssl'), 'enc', '-aes-256-cbc',
               '-pbkdf2', '-iter', '200000', '-md', 'sha256', '-pass', 'stdin',
               '-in', str(source), '-out', str(destination)]
    if decrypt:
        command.append('-d')
    subprocess.run(command, input=secret()+b'\n', check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def mac_key(salt):
    return hashlib.pbkdf2_hmac('sha256', secret(), b'FZGX-build-input-auth-v1'+salt, 200000, 32)


def pack(source, destination, core_revision, original_dol):
    source, destination = Path(source), Path(destination)
    if hashlib.sha1(Path(original_dol).read_bytes()).hexdigest() != DOL_SHA1:
        raise ValueError('Unsupported original executable')
    if len(core_revision) != 40 or any(c not in '0123456789abcdef' for c in core_revision):
        raise ValueError('Invalid core revision')
    files = {name: (source/name).read_bytes() for name in NAMES}
    if any(not data or len(data) > MAX_FILE for data in files.values()):
        raise ValueError('Unexpected build-input size')
    manifest = {'format': 1, 'disc_id': 'GFZE01', 'dol_sha1': DOL_SHA1,
                'core_revision': core_revision,
                'files': {name: {'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()}
                          for name, data in files.items()}}
    with tempfile.TemporaryDirectory(prefix='fzgx-seal-') as tmp:
        plain, cipher = Path(tmp)/'input.zip', Path(tmp)/'input.enc'
        with zipfile.ZipFile(plain, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            z.writestr('manifest.json', json.dumps(manifest, sort_keys=True))
            for name, data in files.items():
                z.writestr(name, data)
        crypt(plain, cipher)
        salt = os.urandom(32)
        body = MAGIC + salt + cipher.read_bytes()
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(body + hmac.digest(mac_key(salt), body, 'sha256'))
    print('Sealed minimum build inputs:', len(files), 'files;', destination.stat().st_size, 'encrypted bytes')


def restore(source, destination, core_revision):
    source, destination = Path(source), Path(destination)
    sealed = source.read_bytes()
    if not sealed.startswith(MAGIC) or len(sealed) < 96 or len(sealed) > MAX_FILE:
        raise ValueError('Invalid encrypted build-input envelope')
    body, tag = sealed[:-32], sealed[-32:]
    if not hmac.compare_digest(hmac.digest(mac_key(body[8:40]), body, 'sha256'), tag):
        raise ValueError('Build-input authentication failed')
    with tempfile.TemporaryDirectory(prefix='fzgx-open-') as tmp:
        cipher, plain = Path(tmp)/'input.enc', Path(tmp)/'input.zip'
        cipher.write_bytes(body[40:])
        crypt(cipher, plain, decrypt=True)
        with zipfile.ZipFile(plain) as z:
            if sorted(z.namelist()) != sorted((*NAMES, 'manifest.json')):
                raise ValueError('Unexpected private input inventory')
            if any(i.file_size > MAX_FILE for i in z.infolist()):
                raise ValueError('Oversized private build input')
            manifest = json.loads(z.read('manifest.json'))
            if (manifest.get('format'), manifest.get('disc_id'), manifest.get('dol_sha1'),
                manifest.get('core_revision')) != (1, 'GFZE01', DOL_SHA1, core_revision):
                raise ValueError('Private build inputs do not match the pinned game/core')
            if set(manifest['files']) != set(NAMES):
                raise ValueError('Incomplete private build inputs')
            verified = {}
            for name in NAMES:
                data = z.read(name)
                if manifest['files'][name] != {'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()}:
                    raise ValueError('Private input digest mismatch')
                verified[name] = data
        if destination.exists():
            raise ValueError('Refusing to overwrite an existing private input directory')
        destination.mkdir(parents=True)
        for name, data in verified.items():
            (destination/name).write_bytes(data)
    print('Restored verified minimum build inputs without ISO or memory card')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=('pack', 'restore'))
    parser.add_argument('source')
    parser.add_argument('destination')
    parser.add_argument('--core-revision', required=True)
    parser.add_argument('--original-dol')
    args = parser.parse_args()
    if args.mode == 'pack':
        if not args.original_dol:
            parser.error('pack requires --original-dol')
        pack(args.source, args.destination, args.core_revision, args.original_dol)
    else:
        restore(args.source, args.destination, args.core_revision)


if __name__ == '__main__':
    try:
        main()
    except Exception as error:
        # Do not print subprocess commands, secrets, private code or payloads.
        raise SystemExit('Private build-input operation failed: '+type(error).__name__)
