#!/usr/bin/env python
import os
import sys
import requests
import re

launchpad   = 'https://launchpad.net/~betonniere/+archive/ubuntu/'
application = 'bellepoule'
major       = None
minor       = None
ubuntu      = 'ubuntu1~xenial'
sha256      = None
v           = None

# --------------------------------
def generate (tpl, out):
    with open (tpl, 'r') as template:
        content = template.read ()
        content = content.replace ('__APPLICATION__', application)
        content = content.replace ('__MAJOR__',       major)
        content = content.replace ('__MINOR__',       minor)
        content = content.replace ('__SHA256__',      sha256)
        content = content.replace ('__V__',           v)

        with open (out, 'w') as output:
            output.write (content)
            output.close ()

# --------------------------------
def get_sha256 ():
    dsc_uri  = launchpad
    dsc_uri += application
    dsc_uri += '/+files/'
    dsc_uri += application
    dsc_uri += '_'
    dsc_uri += major
    dsc_uri += '.'
    dsc_uri += minor
    dsc_uri += ubuntu
    dsc_uri += v
    dsc_uri += '.dsc'

    ubuntu_dsc = requests.get (dsc_uri)
    target = re.search (r'Checksums-Sha256:.*Files:', ubuntu_dsc.content, re.S)
    if target:
        segments = target.group(0).split ()
        if len (segments) > 2:
            return segments[1]

    return None

# --------------------------------
if __name__ == '__main__':
    if getattr (sys, 'frozen', False):
        os.chdir (os.path.dirname (sys.executable))
    else:
        os.chdir (os.path.dirname (os.path.realpath (__file__)))

    if len (sys.argv) is 4:
        major  = sys.argv[1]
        minor  = sys.argv[2]
        v      = sys.argv[3]
        sha256 = get_sha256  ()

        generate ('SRCINFO.tpl',  '.SRCINFO')
        generate ('PKGBUILD.tpl', 'PKGBUILD')
