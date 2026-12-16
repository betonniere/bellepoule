#!/usr/bin/env python3

import argparse
import hashlib
import io
import os
import pathlib
import re
import requests
import rich
import rich.traceback
import shutil
import subprocess
import tarfile
import webbrowser
import zstandard as zstd


# rich.traceback.install(show_locals=True)

ENVIRONMENTS = {
    'mingw64': 'mingw-w64-x86_64',
    'ucrt64': 'mingw-w64-ucrt-x86_64',
    'clang64': 'mingw-w64-clang-x86_64',
}

msys2 = None
msys2_packages = None
lock_path = None
package_prefix = None
database_name = None


# -------------------------------------------------
def select_environment(name):
    global msys2, lock_path, package_prefix, database_name, msys2_packages

    msys2 = f'https://repo.msys2.org/mingw/{name}/'
    lock_path = pathlib.Path(f'winpkg-{name}.lock')
    package_prefix = ENVIRONMENTS[name]
    database_name = f'{name}.db.tar.zst'
    msys2_packages = None


# -------------------------------------------------
class PkgInfo:
    # -----------
    def __init__(self, content):
        self.text = content.read().decode('utf-8')

    # -----------
    def get_dependencies(self):
        all_packages = list_repository(LocalRepository)
        dependencies = []
        for line in self.text.splitlines():
            if line.startswith('depend = '):
                raw_dependency = line.split('=')[1].strip()
                library = raw_dependency.replace(package_prefix + '-', '')
                if not any(
                    d.get('library', '') == library for d in dependencies
                ):
                    dependency = next(
                        (
                            p
                            for p in all_packages
                            if p.get('library', '') == library
                        ),
                        None,
                    )
                    if dependency:
                        dependencies.append(dependency)

        return dependencies


# -------------------------------------------------
class Repository:
    # -----------
    def __init__(self):
        pass

    # -----------
    def uncompress_file(self, filename):
        dctx = zstd.ZstdDecompressor()
        buffer = io.BytesIO()
        decompressor = dctx.stream_writer(buffer)

        self._read_chunks(filename, decompressor)
        decompressor.flush()
        buffer.seek(0)

        return buffer

    # -----------
    def read_file(self, filename):
        buffer = io.BytesIO()
        self._read_chunks(filename, buffer)
        buffer.seek(0)

        return buffer

    # -----------
    def list(self):
        buffer = self.uncompress_file(database_name)

        with tarfile.open(fileobj=buffer, mode='r:*') as tar:
            for member in tar.getmembers():
                if member.isfile():
                    yield member.name.replace('/desc', '-any.pkg.tar.zst')

    # -----------
    def checksums(self):
        buffer = self.uncompress_file(database_name)
        checksums = {}

        with tarfile.open(fileobj=buffer, mode='r:*') as tar:
            for member in tar.getmembers():
                if member.isfile() and member.name.endswith('/desc'):
                    lines = (
                        tar.extractfile(member)
                        .read()
                        .decode('utf-8')
                        .splitlines()
                    )
                    fields = {}
                    for index, line in enumerate(lines):
                        if line in (
                            '%FILENAME%',
                            '%SHA256SUM%',
                        ) and index + 1 < len(lines):
                            fields[line] = lines[index + 1].strip()
                    if len(fields) == 2:
                        checksums[fields['%FILENAME%']] = fields['%SHA256SUM%']

        return checksums


# -------------------------------------------------
class LocalRepository(Repository):
    # -----------
    def __init__(self):
        super().__init__()

        self.path = pathlib.Path('cache')

    # -----------
    def __enter__(self):
        return self

    # -----------
    def __exit__(self, exc_type, exc_val, exc_tb):
        pass

    # -----------
    def _read_chunks(self, filename, buffer):
        path = self.path / filename
        if not path.exists():
            return
        if not path.is_file():
            return

        file = path.open('rb')
        for chunk in iter(lambda: file.read(4096), b''):
            if chunk:
                buffer.write(chunk)

        file.close()

    # -----------
    def write_file(self, filename, buffer):
        local_path = self.path / filename
        with local_path.open('wb') as file:
            file.write(buffer.read())

    # -----------
    def exists(self, filename):
        local_path = self.path / filename
        return local_path.exists()


# -------------------------------------------------
class RemoteRepository(Repository):
    # -----------
    def __init__(self, url=None):
        super().__init__()

        self.url = url or msys2
        self.session = requests.Session()

    # -----------
    def __enter__(self):
        return self

    # -----------
    def __exit__(self, exc_type, exc_val, exc_tb):
        self.session.close()

    # -----------
    def _read_chunks(self, filename, buffer):
        response = self.session.get(self.url + filename, stream=True)
        response.raise_for_status()

        for chunk in response.iter_content(chunk_size=4096):
            if chunk:
                buffer.write(chunk)


# -------------------------------------------------
def list_repository(repository):
    if msys2_packages:
        return msys2_packages

    pattern = re.compile(
        rf'^(?P<architecture>{re.escape(package_prefix)})-(?P<library>.+)-(?P<version>.+-[0-9]+)-any.pkg.tar.zst'
    )

    found_packages = []

    with repository() as rep:
        for filename in rep.list():
            match = pattern.match(filename)
            if not match:
                rich.print(f'[red]<{filename}>[/red]')
                continue

            library = match.group('library')
            version = match.group('version')

            found_packages.append(
                {'library': library, 'version': version, 'filename': filename}
            )

    return found_packages


# -------------------------------------------------
def download(packages):
    all_packages = list_repository(RemoteRepository)
    found_packages = [
        package
        for package in all_packages
        if package.get('library', '') in packages
    ]

    with LocalRepository() as repository:
        checksums = repository.checksums()

    for package in found_packages:
        rich.print(f'Downloading [green]{package["library"]}[/green]...')
        with RemoteRepository() as repository:
            content = repository.read_file(package['filename']).read()

        expected = checksums.get(package['filename'])
        if not expected or hashlib.sha256(content).hexdigest() != expected:
            raise RuntimeError(f'Checksum mismatch for {package["filename"]}')

        destination_path = pathlib.Path('cache') / package['filename']
        partial_path = destination_path.with_name(
            destination_path.name + '.part'
        )
        partial_path.write_bytes(content)
        partial_path.replace(destination_path)


# -------------------------------------------------
def collect_dependencies(package, dependent_module, collected_dependencies):
    if any(
        p.get('library', '') == package['library']
        for p in collected_dependencies
    ):
        return

    rich.print(
        f'Collecting dependencies for [yellow]{package["library"]}[/yellow]...'
    )

    if any(
        p.get('library', '') == package['library']
        for p in collected_dependencies
    ):
        return

    with LocalRepository() as repository:
        if not repository.exists(package['filename']):
            download([package['library']])

        buffer = repository.uncompress_file(package['filename'])

        with tarfile.open(fileobj=buffer, mode='r:*') as tar:
            for member in tar.getmembers():
                if member.isfile() and member.name == '.PKGINFO':
                    buffer = io.BytesIO()
                    with tar.extractfile(member) as buffer:
                        pkginfo = PkgInfo(buffer)
                        for dependency in pkginfo.get_dependencies():
                            if not any(
                                p.get('library', '') == dependency['library']
                                for p in collected_dependencies
                            ):
                                if (
                                    dependent_module
                                    and dependency['library']
                                    == dependent_module
                                ):
                                    continue
                                collect_dependencies(
                                    dependency,
                                    package['library'],
                                    collected_dependencies,
                                )
                                collected_dependencies.append(dependency)
                    break


# -------------------------------------------------
def command_init(args):
    with RemoteRepository() as remote_repository:
        database = remote_repository.read_file(database_name)

        with LocalRepository() as local_repository:
            local_repository.write_file(pathlib.Path(database_name), database)


# -------------------------------------------------
def command_list(args):
    all_packages = list_repository(LocalRepository)
    if args.packages:
        found_packages = [
            package
            for package in all_packages
            if any(pkg in package.get('library', '') for pkg in args.packages)
        ]
    else:
        found_packages = all_packages

    for package in found_packages:
        rich.print(f'Library  : [green]{package["library"]}[/green]')
        rich.print(f'Filename : [yellow]{package["filename"]}[/yellow]')
        rich.print(f'Version  : [blue]{package["version"]}[/blue]')
        print()


# -------------------------------------------------
def command_info(args):
    all_packages = list_repository(LocalRepository)
    found_packages = [
        p for p in all_packages if p.get('library', '') in args.packages
    ]

    if args.remote:
        repository_class = RemoteRepository
    else:
        repository_class = LocalRepository

    for package in found_packages:
        with repository_class() as repository:
            buffer = repository.uncompress_file(package['filename'])

            rich.print(f'Library  : [green]{package["library"]}[/green]')
            rich.print(f'Filename : [yellow]{package["filename"]}[/yellow]')
            rich.print(f'Version  : [blue]{package["version"]}[/blue]')

            dependencies = []
            try:
                with tarfile.open(fileobj=buffer, mode='r:*') as tar:
                    for member in tar.getmembers():
                        if member.isfile() and member.name == '.PKGINFO':
                            buffer = io.BytesIO()
                            with tar.extractfile(member) as buffer:
                                pkginfo = PkgInfo(buffer)
                                for dependency in pkginfo.get_dependencies():
                                    if dependency not in dependencies:
                                        dependencies.append(
                                            dependency['library']
                                        )
                            break
            except tarfile.ReadError:
                pass

            rich.print(f'Depends  : [green]{dependencies}[/green]')


# -------------------------------------------------
def find_orphan_package(name):
    # Packages dropped from the sync database can still be present in the repository directory
    pattern = re.compile(
        rf'href="({re.escape(package_prefix)}-{re.escape(name)}-(\d[^"]*-[0-9]+)-any\.pkg\.tar\.zst)"'
    )
    response = requests.get(msys2)
    response.raise_for_status()

    candidates = pattern.findall(response.text)
    if not candidates:
        return None

    filename, version = candidates[-1]
    path = pathlib.Path('cache') / filename
    if not path.exists():
        rich.print(
            f'Downloading [green]{name}[/green] (not in {database_name})...'
        )
        with RemoteRepository() as repository:
            content = repository.read_file(filename).read()
        partial_path = path.with_name(path.name + '.part')
        partial_path.write_bytes(content)
        partial_path.replace(path)

    return {'library': name, 'version': version, 'filename': filename}


# -------------------------------------------------
def resolve_packages(names):
    all_packages = list_repository(LocalRepository)
    found_packages = [p for p in all_packages if p.get('library', '') in names]

    for name in names:
        if not any(p['library'] == name for p in found_packages):
            orphan = find_orphan_package(name)
            if orphan:
                found_packages.append(orphan)
                continue
            rich.print(
                f'[red]Package not found in {database_name}: {name}[/red]'
            )

    dependencies = []
    for package in found_packages:
        collect_dependencies(package, None, dependencies)
        if not any(
            p.get('library', '') == package['library'] for p in dependencies
        ):
            dependencies.append(package)

    return dependencies


# -------------------------------------------------
def extract_packages(dependencies):
    with LocalRepository() as repository:
        for dependency in dependencies:
            rich.print(
                f'Installing dependency [blue]{dependency["library"]}[/blue]...'
            )

            buffer = repository.uncompress_file(dependency['filename'])
            with tarfile.open(fileobj=buffer, mode='r:*') as tar:
                for member in tar.getmembers():
                    path = pathlib.Path('root') / member.name
                    if path.exists() and member.isfile():
                        path.chmod(0o644)

                tar.extractall(path='root', filter='data')


# -------------------------------------------------
def sha256_of(path):
    digest = hashlib.sha256()
    with path.open('rb') as file:
        for chunk in iter(lambda: file.read(1 << 20), b''):
            digest.update(chunk)

    return digest.hexdigest()


# -------------------------------------------------
def read_lock():
    if not lock_path.exists():
        raise SystemExit(
            f'{lock_path} not found: run "winpkg.py lock <packages>" first'
        )

    entries = []
    for line in lock_path.read_text().splitlines():
        line = line.strip()
        if line and not line.startswith('#'):
            library, filename, sha256, url = line.split()
            entries.append(
                {
                    'library': library,
                    'filename': filename,
                    'sha256': sha256,
                    'url': url,
                }
            )

    return entries


# -------------------------------------------------
def fetch_locked(entry):
    path = pathlib.Path('cache') / entry['filename']

    if path.exists():
        if sha256_of(path) == entry['sha256']:
            return
        rich.print(
            f'[red]Bad checksum, downloading again: {entry["filename"]}[/red]'
        )

    rich.print(f'Downloading [green]{entry["library"]}[/green]...')
    with RemoteRepository(entry['url']) as repository:
        content = repository.read_file(entry['filename']).read()

    if hashlib.sha256(content).hexdigest() != entry['sha256']:
        raise RuntimeError(f'Checksum mismatch for {entry["filename"]}')

    partial_path = path.with_name(path.name + '.part')
    partial_path.write_bytes(content)
    partial_path.replace(path)


# -------------------------------------------------
def command_lock(args):
    dependencies = resolve_packages(args.packages)

    lines = [
        '# Generated by "winpkg.py lock". Columns: library filename sha256 repository-url'
    ]
    for dependency in sorted(dependencies, key=lambda d: d['library']):
        path = pathlib.Path('cache') / dependency['filename']
        lines.append(
            f'{dependency["library"]} {dependency["filename"]} {sha256_of(path)} {msys2}'
        )

    lock_path.write_text('\n'.join(lines) + '\n')
    rich.print(
        f'[green]{len(dependencies)}[/green] packages written to {lock_path}'
    )


# -------------------------------------------------
def command_install(args):
    if args.packages:
        extract_packages(resolve_packages(args.packages))
        return

    entries = read_lock()
    for entry in entries:
        fetch_locked(entry)

    wanted = {e['filename'] for e in entries}
    for path in pathlib.Path('cache').glob(f'{package_prefix}-*.pkg.tar.zst'):
        if path.name not in wanted:
            rich.print(f'Removing [red]{path.name}[/red]')
            path.unlink()

    shutil.rmtree('root', ignore_errors=True)
    extract_packages(entries)


# -------------------------------------------------
def command_dlls(args):
    root = pathlib.Path('root') / args.env
    search_dirs = [root / 'bin']

    if args.toolchain:
        toolchain = pathlib.Path(args.toolchain)
        sysroot = toolchain / 'x86_64-w64-mingw32'
        objdump = str(toolchain / 'bin' / 'llvm-objdump')
        search_dirs.append(sysroot / 'bin')
    else:
        sysroot = pathlib.Path('/usr/x86_64-w64-mingw32')
        objdump = 'x86_64-w64-mingw32-objdump'

    # Windows DLL names are case insensitive
    available = {}
    for directory in search_dirs:
        for dll in directory.glob('*.dll'):
            available.setdefault(dll.name.lower(), dll)

    # An import library exists for every system DLL (kernel32, ...)
    system = {
        lib.name[3:-2].lower() for lib in (sysroot / 'lib').glob('lib*.a')
    }

    # Libraries loaded at runtime are invisible in the import tables
    roots = [pathlib.Path(e) for e in args.executables]
    roots += sorted((root / 'bin').glob('gspawn-*.exe'))
    roots += sorted(
        (root / 'lib' / 'gdk-pixbuf-2.0' / '2.10.0' / 'loaders').glob('*.dll')
    )
    roots += sorted(
        (root / 'lib' / 'gtk-2.0' / '2.10.0' / 'engines').glob('*.dll')
    )

    def imports(path):
        output = subprocess.run(
            [objdump, '-p', str(path)],
            capture_output=True,
            text=True,
            check=True,
        ).stdout
        return re.findall(r'DLL Name: (\S+)', output)

    required = {}
    unknown = set()
    pending = list(roots)
    visited = set()
    while pending:
        path = pending.pop()
        if path in visited:
            continue
        visited.add(path)

        for name in imports(path):
            key = name.lower()
            if key in required:
                continue
            if key in available:
                required[key] = available[key]
                pending.append(available[key])
            elif not (
                key.startswith(('api-ms-', 'ext-ms-'))
                or pathlib.Path(key).stem in system
            ):
                unknown.add(name)

    lines = ['; Generated by "winpkg.py dlls": do not edit']
    for path in sorted(required.values(), key=lambda p: p.name.lower()):
        if path.parent == root / 'bin':
            source = '{#MINGW}\\bin\\' + path.name
        else:
            source = 'Z:' + str(path.resolve()).replace('/', '\\')
        lines.append(
            f'Source: "{source}"; DestDir: "{{app}}\\bin"; Flags: ignoreversion'
        )

    for path in roots:
        if path.parent == root / 'bin':
            lines.append(
                f'Source: "{{#MINGW}}\\bin\\{path.name}"; DestDir: "{{app}}\\bin"; Flags: ignoreversion'
            )

    pathlib.Path(args.output).write_text('\n'.join(lines) + '\n')
    rich.print(f'[green]{len(required)}[/green] DLL written to {args.output}')
    for name in sorted(unknown):
        rich.print(f'[red]Unresolved DLL: {name}[/red]')


# -------------------------------------------------
def command_browse(args):
    webbrowser.open(msys2)


# -------------------------------------------------
def parseArgs():
    parser = argparse.ArgumentParser(description='Msys2 package manager')
    parser.add_argument(
        '--env',
        choices=sorted(ENVIRONMENTS),
        default=os.environ.get('WINPKG_ENV', 'ucrt64'),
        help='MSYS2 environment (default: $WINPKG_ENV or ucrt64).',
    )
    parsers = parser.add_subparsers(dest='parser', help='Available command(s)')

    # init
    description = 'Init the local package database.'
    sub_parser = parsers.add_parser(
        'init', help=description, description=description
    )
    sub_parser.set_defaults(func=command_init)

    # list
    description = 'Display the contents of the package database.'
    sub_parser = parsers.add_parser(
        'list', help=description, description=description
    )
    sub_parser.set_defaults(func=command_list)
    sub_parser.add_argument('packages', nargs='*')

    # info
    description = 'Display detailed information about packages.'
    sub_parser = parsers.add_parser(
        'info', help=description, description=description
    )
    sub_parser.set_defaults(func=command_info)
    sub_parser.add_argument('packages', nargs='+')
    sub_parser.add_argument(
        '--remote',
        action='store_true',
        help='Fetch package information from remote repository instead of local cache.',
    )

    # install
    description = 'Install the packages from winpkg.lock (or the given packages, ignoring the lock).'
    sub_parser = parsers.add_parser(
        'install', help=description, description=description
    )
    sub_parser.set_defaults(func=command_install)
    sub_parser.add_argument('packages', nargs='*')

    # lock
    description = 'Write winpkg.lock (exact files + SHA256) for the packages and their dependencies.'
    sub_parser = parsers.add_parser(
        'lock', help=description, description=description
    )
    sub_parser.set_defaults(func=command_lock)
    sub_parser.add_argument('packages', nargs='+')

    # dlls
    description = 'List the DLL required by executables (recursively) as an Inno Setup include file.'
    sub_parser = parsers.add_parser(
        'dlls', help=description, description=description
    )
    sub_parser.set_defaults(func=command_dlls)
    sub_parser.add_argument('executables', nargs='+')
    sub_parser.add_argument('-o', '--output', default='dlls.iss')
    sub_parser.add_argument(
        '--toolchain',
        help='UCRT toolchain directory (llvm-mingw). Default: system mingw-w64.',
    )

    # browse
    description = 'Open repo.msys2.org.'
    sub_parser = parsers.add_parser(
        'browse', help=description, description=description
    )
    sub_parser.set_defaults(func=command_browse)

    return parser.parse_args()


# -------------------------------------------------
def main():
    args = parseArgs()
    select_environment(args.env)
    if hasattr(args, 'func'):
        args.func(args)


# -------------------------------------------------
if __name__ == '__main__':
    main()
