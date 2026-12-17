#!/usr/bin/env python3
# VPC reader.
#
# Re-implements scripts/waifulib/vpc_parser.py (parse_vpcs), with one difference: that script decides
# the `[$WIN32]`-style conditions while waf runs (so it knows the platform), here they are turned
# into CMake conditions, so the result is valid for every platform.
import os
import re

from waftocmake.conditions import negate, paren

TRUE, FALSE = "TRUE", "FALSE"


# ---------------------------------------------------------------- tiny boolean algebra on CMake expressions

def c_not(p):
    if p == TRUE:
        return FALSE
    if p == FALSE:
        return TRUE
    return negate(p)


def c_and(parts):
    out = []
    for p in parts:
        if p == FALSE:
            return FALSE
        if p != TRUE and p not in out:
            out.append(p)
    if any(c_not(p) in out for p in out):
        return FALSE
    if not out:
        return TRUE
    return out[0] if len(out) == 1 else " AND ".join(paren(p) for p in out)


def c_or(parts):
    out = []
    for p in parts:
        if p == TRUE:
            return TRUE
        if p != FALSE and p not in out:
            out.append(p)
    if any(c_not(p) in out for p in out):
        return TRUE
    if not out:
        return FALSE
    return out[0] if len(out) == 1 else " OR ".join(paren(p) for p in out)


# ---------------------------------------------------------------- names usable in `[$NAME]`

# In waf these names are "defined" when the matching platform defines are in env.DEFINES
# (see define_platform() in the root wscript).
PLATFORM_NAMES = {
    'WIN32': 'WIN32', '_WIN32': 'WIN32',
    'POSIX': 'NOT WIN32', '_POSIX': 'NOT WIN32', 'PLATFORM_POSIX': 'NOT WIN32',
    'LINUX': 'LINUX OR ANDROID', '_LINUX': 'LINUX OR ANDROID',   # android defines LINUX=1 too
    'ANDROID': 'ANDROID', '_ANDROID': 'ANDROID',
    'OSX': 'APPLE', '_OSX': 'APPLE',
    'X360': FALSE, '_X360': FALSE, 'PS3': FALSE, '_PS3': FALSE,
}

_STATEMENT = re.compile(r'\[.*\]')
_TOKEN = re.compile(r'\s*(&&|\|\||!|\(|\)|[A-Za-z0-9_.]+)')


class VpcError(Exception):
    pass


def fix_dos_path(path, workdir):
    """Same as vpc_parser.fix_dos_path: '\\' -> '/', file name matched case-insensitively on disk."""
    path = path.replace('\\', '/')
    p = path.split('/')

    filename = p[-1]
    find_path = '/'.join(p[0:len(p) - 1])
    find_path = './' if find_path == '' else find_path + '/'

    real_dir = os.path.join(workdir, find_path)
    if not os.path.isdir(real_dir):
        return find_path + filename

    for file in os.listdir(real_dir):
        if file == filename or file.lower() == filename.lower():
            return find_path + file
    return find_path + filename


class VpcResult:
    def __init__(self):
        self.sources = []    # [(path, cmake condition)], order matters
        self.includes = []
        self.defines = []


class VpcEvaluator:
    """One instance per game (it remembers the defines of the vpcs it has already read, as the
    original did)."""

    def __init__(self, workdir, basedir, env_resolver=None, warn=None):
        self.workdir = str(workdir)
        self.basedir = basedir
        self.env_resolver = env_resolver or (lambda name: None)
        self.warn = warn or (lambda msg: None)
        self.known = []            # [(define name, condition)] from already processed vpcs
        self.unresolved = set()

    # ------------------------------------------------------------ conditions

    def resolve(self, name):
        if name == '1':
            return TRUE
        if name == '0':
            return FALSE

        parts = []
        if name in PLATFORM_NAMES:
            parts.append(PLATFORM_NAMES[name])
        else:
            env = self.env_resolver(name)
            if env is not None:
                parts.append(env)
        parts += [cond for n, cond in self.known if n == name]

        if not parts:
            self.unresolved.add(name)
            return FALSE      # not defined => false, exactly what compute_statement() did
        return c_or(parts)

    def condition(self, text):
        """'[$WIN32 && !$X360]' -> CMake expression"""
        text = re.sub(r'\[|\]|\$', '', text)
        tokens = _TOKEN.findall(text)
        pos = 0

        def peek():
            return tokens[pos] if pos < len(tokens) else None

        def take():
            nonlocal pos
            pos += 1
            return tokens[pos - 1]

        def p_or():
            parts = [p_and()]
            while peek() == '||':
                take()
                parts.append(p_and())
            return c_or(parts)

        def p_and():
            parts = [p_not()]
            while peek() == '&&':
                take()
                parts.append(p_not())
            return c_and(parts)

        def p_not():
            tok = peek()
            if tok is None:
                raise VpcError(f"unexpected end of '{text}'")
            if tok == '!':
                take()
                return c_not(p_not())
            if tok == '(':
                take()
                v = p_or()
                if peek() != ')':
                    raise VpcError(f"missing ')' in '{text}'")
                take()
                return v
            if tok in ('&&', '||', ')'):
                raise VpcError(f"unexpected '{tok}' in '{text}'")
            return self.resolve(take())

        try:
            value = p_or()
            if pos != len(tokens):
                raise VpcError(f"cannot parse '{text}'")
            return value
        except VpcError as e:
            self.warn(str(e))
            return FALSE

    # ------------------------------------------------------------ file reading

    def read_blocks(self, path):
        """vpc -> {top level line: [(line, condition), ...]}, same structure as the original."""
        # newline=None: CRLF files work on every platform
        with open(path, 'r', encoding='utf-8-sig', errors='replace') as fh:
            text = fh.read().replace('\\\n', ';')

        ret = {}
        cur_key = ''
        depth = 0

        for line in text.split('\n'):
            if line == '' or line.strip().startswith('//'):
                continue

            cond = TRUE
            m = _STATEMENT.search(line)
            if m:
                cond = self.condition(m.group(0))
                if cond == FALSE:
                    continue
                if cond != TRUE and line.lstrip().startswith('$Folder'):
                    # vpc_parser never looked at folders, their files were always included
                    self.warn(f"condition on $Folder is ignored (as vpc_parser did): {line.strip()}")
                    cond = TRUE

            if line.startswith('$') and depth == 0:
                ret[line] = []
                cur_key = line
            elif line == '{':
                depth += 1
            elif line == '}':
                depth -= 1
            elif depth > 0:
                ret[cur_key].append((line, cond))

        return ret

    # ------------------------------------------------------------ evaluation

    def evaluate(self, vpcs):
        res = VpcResult()

        for vpc in vpcs:
            path = os.path.join(self.workdir, vpc)
            if not os.path.isfile(path):
                raise FileNotFoundError(path)

            ret = self.read_blocks(path)

            project = next((k for k in ret if '$Project' in k), None)
            if project is None:
                self.warn(f"{vpc}: no $Project block")
            for line, cond in ret.get(project, []):
                if '-$File' in line and '.h"' not in line:
                    for k in line.split(';'):
                        path_ = self.file_of(k)
                        if path_ is not None:
                            self.remove_source(res.sources, path_, cond)

                elif '$File' in line and '.h"' not in line:
                    for j in line.split(';'):
                        path_ = self.file_of(j)
                        if path_ is not None:
                            res.sources.append((path_, cond))

            added = []
            for line, cond in ret.get('$Configuration', []):
                if '$PreprocessorDefinitions' in line:
                    value = self.quoted(line.replace('$BASE', ''))
                    for j in re.split(';|,', value):
                        if j != '' and (j, cond) not in res.defines:
                            res.defines.append((j, cond))
                            added.append((j, cond))

                if '$AdditionalIncludeDirectories' in line:
                    value = self.quoted(line.replace('$BASE', '').replace('$SRCDIR', self.basedir))
                    for j in re.split(';|,', value):
                        j = j.replace('\\', '/')
                        if j != '' and (j, cond) not in res.includes:
                            res.includes.append((j, cond))

            # conditions of the next vpcs see the defines of this one
            for name, cond in added:
                self.known.append((name.split('=')[0], cond))

        return res

    def quoted(self, line):
        parts = line.split('"')
        return parts[1] if len(parts) > 1 else ''

    def file_of(self, chunk):
        chunk = chunk.replace('$SRCDIR', self.basedir)
        parts = chunk.split('"')
        if len(parts) < 2:
            return None
        return fix_dos_path(parts[1], self.workdir)

    @staticmethod
    def remove_source(sources, path, cond):
        """-$File: drops the first earlier entry of that file (like the original), when `cond` holds."""
        for idx, (p, c) in enumerate(sources):
            if p == path:
                keep = c_and([c, c_not(cond)])
                if keep == FALSE:
                    del sources[idx]
                else:
                    sources[idx] = (p, keep)
                return


# ---------------------------------------------------------------- results per game -> conditional lists

def group_by_games(per_game, all_games):
    """per_game: {game: [(item, condition)]} -> [(set of games, condition, [items])]

    Items that are identical in every game (and under the same condition) end up in one group
    without a game condition, so base files are written once instead of once per game."""
    order = []                  # (item, cond) in first-seen order
    where = {}                  # (item, cond) -> set of games
    for game, entries in per_game.items():
        merged = {}
        for item, cond in entries:
            merged.setdefault(item, []).append(cond)
        for item, conds in merged.items():
            key = (item, c_or(conds))
            if key not in where:
                where[key] = set()
                order.append(key)
            where[key].add(game)

    groups, index = [], {}
    for item, cond in order:
        gk = (frozenset(where[(item, cond)]), cond)
        if gk not in index:
            index[gk] = len(groups)
            groups.append((gk[0], cond, []))
        groups[index[gk]][2].append(item)
    return groups
