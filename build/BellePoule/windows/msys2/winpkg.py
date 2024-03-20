#!/usr/bin/env python3

import argparse
import io
import pathlib
import re
import requests
import rich
import rich.traceback
import tarfile
import webbrowser
import zstandard as zstd


# rich.traceback.install(show_locals=True)

msys2 = 'https://repo.msys2.org/mingw/mingw64/'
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
                library = raw_dependency.replace('mingw-w64-x86_64-', '')
                if not any(d.get('library', '') == library for d in dependencies):
                    dependency = next((p for p in all_packages if p.get('library', '') == library), None)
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
        buffer = self.uncompress_file('mingw64.db.tar.zst')

        with tarfile.open(fileobj=buffer, mode='r:*') as tar:
            for member in tar.getmembers():
                if member.isfile():
                    yield member.name.replace('/desc', '-any.pkg.tar.zst')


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
    def __init__(self):
        super().__init__()

        self.url = msys2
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

    pattern = re.compile(r'^(?P<architecture>mingw-w64-x86_64)-(?P<library>.+)-(?P<version>.+-[0-9]+)-any.pkg.tar.zst')

    found_packages = []

    with repository() as rep:
        for filename in rep.list():
            match = pattern.match(filename)
            if not match:
                rich.print(f'[red]<{filename}>[/red]')
                continue

            library = match.group('library')
            version = match.group('version')

            found_packages.append({'library': library, 'version': version, 'filename': filename})

    return found_packages


# -------------------------------------------------
def download(packages):
    all_packages = list_repository(RemoteRepository)
    found_packages = [package for package in all_packages if package.get('library', '') in packages]

    for package in found_packages:
        rich.print(f'Downloading [green]{package["library"]}[/green]...')
        with RemoteRepository() as repository:
            source = repository.read_file(package['filename'])
            destination_path = pathlib.Path('cache') / package['filename']
            with destination_path.open('wb') as destination:
                destination.write(source.read())


# -------------------------------------------------
def collect_dependencies(package, dependent_module, collected_dependencies):
    if any(p.get('library', '') == package['library'] for p in collected_dependencies):
        return

    rich.print(f'Collecting dependencies for [yellow]{package["library"]}[/yellow]...')

    if any(p.get('library', '') == package['library'] for p in collected_dependencies):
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
                            if not any(p.get('library', '') == dependency['library'] for p in collected_dependencies):
                                if dependent_module and dependency['library'] == dependent_module:
                                    continue
                                collect_dependencies(dependency, package['library'], collected_dependencies)
                                collected_dependencies.append(dependency)
                    break


# -------------------------------------------------
def command_init(args):
    global msys2_packages
    msys2_packages = None

    database_name = 'mingw64.db.tar.zst'

    with RemoteRepository() as remote_repository:
        database = remote_repository.read_file(database_name)

        with LocalRepository() as local_repository:
            local_repository.write_file(pathlib.Path(database_name), database)


# -------------------------------------------------
def command_list(args):
    all_packages = list_repository(LocalRepository)
    if args.packages:
        found_packages = [package for package in all_packages
                          if any(pkg in package.get('library', '') for pkg in args.packages)]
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
    found_packages = [p for p in all_packages if p.get('library', '') in args.packages]

    if args.remote:
        repository_class = RemoteRepository
    else:
        repository_class = LocalRepository

    for package in found_packages:
        repository = None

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
                                        dependencies.append(dependency['library'])
                            break
            except tarfile.ReadError:
                pass

            rich.print(f'Version  : [green]{dependencies}[/green]')


# -------------------------------------------------
def command_install(args):
    all_packages = list_repository(LocalRepository)
    found_packages = [p for p in all_packages if p.get('library', '') in args.packages]

    dependencies = []
    for package in found_packages:
        collect_dependencies(package, None, dependencies)
        if not any(p.get('library', '') == package['library'] for p in dependencies):
            dependencies.append(package)

    with LocalRepository() as repository:
        for dependency in dependencies:
            rich.print(f'Installing dependency [blue]{dependency["library"]}[/blue]...')

            buffer = repository.uncompress_file(dependency['filename'])
            with tarfile.open(fileobj=buffer, mode='r:*') as tar:
                for member in tar.getmembers():
                    path = pathlib.Path('root') / member.name
                    if path.exists() and member.isfile():
                        path.chmod(0o644)

                tar.extractall(path='root')


# -------------------------------------------------
def command_browse(args):
    webbrowser.open(msys2)


# -------------------------------------------------
def parseArgs():
    parser = argparse.ArgumentParser(description='Msys2 package manager')
    parsers = parser.add_subparsers(dest='parser', help='Available command(s)')

    # init
    description = 'Init the local package database.'
    sub_parser = parsers.add_parser('init', help=description, description=description)
    sub_parser.set_defaults(func=command_init)

    # list
    description = 'Display the contents of the package database.'
    sub_parser = parsers.add_parser('list', help=description, description=description)
    sub_parser.set_defaults(func=command_list)
    sub_parser.add_argument('packages', nargs='*')

    # info
    description = 'Display detailed information about packages.'
    sub_parser = parsers.add_parser('info', help=description, description=description)
    sub_parser.set_defaults(func=command_info)
    sub_parser.add_argument('packages', nargs='+')
    sub_parser.add_argument('--remote',
                            action='store_true',
                            help='Fetch package information from remote repository instead of local cache.')

    # install
    description = 'Install packages.'
    sub_parser = parsers.add_parser('install', help=description, description=description)
    sub_parser.set_defaults(func=command_install)
    sub_parser.add_argument('packages', nargs='+')

    # browse
    description = 'Open repo.msys2.org.'
    sub_parser = parsers.add_parser('browse', help=description, description=description)
    sub_parser.set_defaults(func=command_browse)

    return parser.parse_args()


# -------------------------------------------------
def main():
    args = parseArgs()
    if hasattr(args, 'func'):
        args.func(args)


# -------------------------------------------------
if __name__ == '__main__':
    main()
