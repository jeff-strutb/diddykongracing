"""Rewordings of a function: each takes the tree of csyntax.py, changes one thing at random and returns whether it did. A
rewording may change what the C means: only one that compiles to the ROM's bytes is ever kept, and then it means what the ROM does."""
import csyntax

INTS = ['s32', 'u32', 'long', 'BOOL', 'bool', 'fx32', 'unsigned long', 's16', 'u16', 'u8', 's8', 'same_enum']
HELP = '''typedef enum { SAME_NONE } same_enum;
static inline s32 same_s32(s32 a) { return a; }
static inline u32 same_u32(u32 a) { return a; }
static inline long same_long(long a) { return a; }
static inline BOOL same_not(BOOL a) { return !a; }
static inline bool same_bool(bool a) { return a; }
static inline BOOL same_eq(s32 a, s32 b) { return a == b; }
static inline BOOL same_ne(s32 a, s32 b) { return a != b; }
static inline s32 same_add(s32 a, s32 b) { return a + b; }
static inline s32 same_sub(s32 a, s32 b) { return a - b; }
static inline s32 same_mul(s32 a, s32 b) { return a * b; }
static inline s32 same_plus(s32 a, s32 b) { a += b; return a; }             /* changes its own parameter: the sum is kept as a value */
static inline s32 same_less(s32 a, s32 b) { a -= b; return a; }
static inline s32 same_or(s32 a, s32 b) { a |= b; return a; }
static inline s32 same_and(s32 a, s32 b) { a &= b; return a; }
static inline s32 same_shr(s32 a, s32 b) { a >>= b; return a; }
static inline s32 same_shl(s32 a, s32 b) { a <<= b; return a; }
#ifdef __cplusplus
}
template <class T> static inline T same_read(const T &a) { return a; }      /* as a member function that is const reads a field */
template <class T> static inline same_enum same_kind(const T &a) { return (same_enum) a; }
extern "C" {
#endif
'''
SWAP = {'<': '>', '>': '<', '<=': '>=', '>=': '<=', '==': '==', '!=': '!='}
NOT = {'<': '>=', '>': '<=', '<=': '>', '>=': '<', '==': '!=', '!=': '=='}


def tidy(s):
    """every body is a block"""
    k = s[0]
    if k == 'block':
        for q in s[1]:
            tidy(q)
    for i in dict([('if', (2, 3)), ('while', (2,)), ('switch', (2,)), ('do', (2,)), ('for', (4,))]).get(k, ()):
        if s[i] is None:
            continue
        if s[i][0] != 'block' and not (i == 3 and s[i][0] == 'if'):
            s[i] = ['block', [] if s[i][0] == 'empty' else [s[i]]]
        tidy(s[i])
    return s


def lists(s, out=None):
    """every list of statements"""
    out = [] if out is None else out
    k = s[0]
    if k == 'block':
        out.append(s[1])
        for q in s[1]:
            lists(q, out)
    elif k == 'if':
        lists(s[2], out)
        if s[3]:
            lists(s[3], out)
    elif k in ('while', 'switch', 'do'):
        lists(s[2], out)
    elif k == 'for':
        lists(s[4], out)
    return out


def under(e, hold, i, out, lv=False):
    """every expression with the list that holds it; lv: it is written to or its address taken"""
    out.append((hold, i, e, lv))
    k = e[0]
    if k == 'bin':
        under(e[2], e, 2, out), under(e[3], e, 3, out)
    elif k == 'as':
        under(e[2], e, 2, out, True), under(e[3], e, 3, out)
    elif k == 'comma':
        under(e[1], e, 1, out), under(e[2], e, 2, out)
    elif k == 'tern':
        for j in (1, 2, 3):
            under(e[j], e, j, out)
    elif k == 'un':
        under(e[2], e, 2, out, e[1] in ('&', '++', '--', 'sizeof '))
    elif k == 'cast':
        under(e[2], e, 2, out)
    elif k == 'post':
        under(e[2], e, 2, out, True)
    elif k == 'call':
        if e[1][0] != 'id':
            under(e[1], e, 1, out, True)
        for j in range(len(e[2])):
            under(e[2][j], e[2], j, out)
    elif k == 'idx':
        under(e[1], e, 1, out, lv), under(e[2], e, 2, out)
    elif k == 'mem':
        under(e[2], e, 2, out, lv and e[1] == '.')
    return out


def own(s):
    """the expressions of a statement itself, not of those inside it"""
    k, out = s[0], []
    if k in ('expr', 'return', 'if', 'while', 'switch', 'do') and s[1]:
        under(s[1], s, 1, out)
    elif k == 'decl':
        for d in s[2]:
            if d[3] and d[3][0] != 'raw' and not (d[3][0] == 'id' and d[3][1][:1] == '{'):
                under(d[3], d, 3, out)
    elif k == 'for':
        out += own(s[1])
        for j in (2, 3):
            if s[j]:
                under(s[j], s, j, out)
    return out


def all_expr(body):
    return [(L, i) + e for L in lists(body) for i, s in enumerate(L) for e in own(s)]


def uses(node, name):
    """how often the name stands in a tree"""
    if isinstance(node, list):
        if len(node) == 2 and node[0] == 'id' and node[1] == name:
            return 1
        if len(node) == 2 and node[0] == 'raw':
            return node[1].split().count(name)
        return sum(uses(q, name) for q in node)
    return 0


def put(node, name, new):
    for i, q in enumerate(node):
        if isinstance(q, list):
            if len(q) == 2 and q[0] == 'id' and q[1] == name:
                node[i] = new
            else:
                put(q, name, new)


def decls(body):
    """(list, place, statement, declarator)"""
    return [(L, i, s, d) for L in lists(body) for i, s in enumerate(L) if s[0] == 'decl' for d in s[2]]


def negate(e):
    if e[0] == 'bin' and e[1] in NOT:
        return ['bin', NOT[e[1]], e[2], e[3]]
    if e[0] == 'un' and e[1] == '!':
        return e[2]
    if e[0] == 'bin' and e[1] in ('&&', '||'):
        return ['bin', '||' if e[1] == '&&' else '&&', negate(e[2]), negate(e[3])]
    return ['un', '!', e]


class Rewrite:
    def __init__(self, r, hot=None):
        self.r, self.n, self.hot, self.near = r, 0, hot, None

    def one(self, body):
        self.near = None
        if self.hot:                                    # the statements whose text is among those that matter
            self.near = {id(s) for L in lists(body) for s in L if csyntax.w(s, 0)[0].strip() in self.hot}
        for _ in range(30):
            f = self.r.choices(self.KINDS, self.ODDS)[0]
            if f(self, body):
                return f.__name__
        return None

    def spot(self, body, least=1):
        ls = [L for L in lists(body) if len(L) >= least]
        if not ls:
            return None, 0
        if self.near:
            c = [(L, i) for L in ls for i, s in enumerate(L) if id(s) in self.near]
            if c:
                return self.r.choice(c)
        L = self.r.choices(ls, [len(q) for q in ls])[0]
        return L, self.r.randrange(len(L))

    def pick(self, body, ok):
        c = [e for e in all_expr(body) if ok(e)]
        if self.near:
            c = [e for e in c if id(e[0][e[1]]) in self.near] or c
        return self.r.choice(c) if c else None

    # ---- the order of statements ----
    def swap(self, b):
        L, i = self.spot(b, 2)
        if L is None or i + 1 >= len(L):
            return False
        L[i], L[i + 1] = L[i + 1], L[i]
        return True

    def move(self, b):
        L, i = self.spot(b, 3)
        if L is None:
            return False
        s = L.pop(i)
        L.insert(max(0, min(len(L), i + self.r.choice([-4, -3, -2, -2, 2, 2, 3, 4]))), s)
        return True

    def in_out(self, b):
        """a statement into the block behind it, or out of one"""
        L, i = self.spot(b, 2)
        if L is None or L[i][0] in ('decl', 'label'):
            return False
        for j in (i + 1, i - 1):
            if 0 <= j < len(L) and (q := lists(L[j])):
                M = self.r.choice(q)
                M.insert(0 if j > i else len(M), L[i])
                L.pop(i)
                return True
        return False

    # ---- declarations ----
    def split(self, b):
        """a value given behind the declaration, or the other way round"""
        ds = decls(b)
        if not ds:
            return False
        L, i, s, d = self.r.choice(ds)
        if d[3] and not (d[3][0] == 'id' and d[3][1][:1] == '{') and not d[2]:
            if 'const' in s[1].split() and not d[0]:
                s[1] = ' '.join(q for q in s[1].split() if q != 'const')
            at = L.index(s) + 1
            L.insert(at, ['expr', ['as', '=', ['id', d[1]], d[3]]])
            d[3] = None
            return True
        for j in range(i + 1, len(L)):
            q = L[j]
            if q[0] == 'expr' and q[1][0] == 'as' and q[1][1] == '=' and q[1][2] == ['id', d[1]]:
                L[j] = ['decl', s[1], [[d[0], d[1], d[2], q[1][3]]]]
                s[2].remove(d)
                if not s[2]:
                    L.remove(s)
                return True
            if uses(q, d[1]):
                return False
        return False

    def order(self, b):
        """another order of declaration"""
        ds = [x for x in decls(b) if not x[3][3]]
        if len(ds) < 2:
            return False
        L, i, s, d = self.r.choice(ds)
        if self.r.random() < .4 and len(s[2]) > 1:
            j = s[2].index(d)
            k = self.r.randrange(len(s[2]))
            s[2][j], s[2][k] = s[2][k], s[2][j]
            return j != k
        s[2].remove(d)
        if not s[2]:
            L.remove(s)
        M, j, t, e = self.r.choice([x for x in ds if x[3] is not d])
        at = next((k for k, q in enumerate(M) if q is t), 0) + self.r.randrange(2)
        M.insert(at, ['decl', s[1], [d]])
        return True

    def up_down(self, b):
        """a declaration at the head of the function, or at its place"""
        ds = [x for x in decls(b) if not x[3][3]]
        if not ds:
            return False
        L, i, s, d = self.r.choice(ds)
        s[2].remove(d)
        if not s[2]:
            L.remove(s)
        if L is not b[1] or self.r.random() < .3:
            b[1].insert(self.r.choice([0, 0, sum(q[0] == 'decl' for q in b[1][:8])]), ['decl', s[1], [d]])
        else:
            c = [M for M in lists(b) if uses(['block', M], d[1])]
            M = self.r.choice(c) if c else b[1]
            M.insert(0, ['decl', s[1], [d]])
        return True

    def kind(self, b):
        """another type for a number"""
        ds = [x for x in decls(b) if not x[3][0] and not x[3][2] and x[2][1] in INTS + ['int', '_Bool']]
        if not ds:
            return False
        L, i, s, d = self.r.choice(ds)
        t = self.r.choices(INTS, [8, 8, 8, 4, 9, 1, 2, 1, 2, 2, 1, 7])[0]
        if t == s[1]:
            return False
        if len(s[2]) == 1:
            s[1] = t
        else:
            j = s[2].index(d)
            s[2].remove(d)
            L.insert(L.index(s) + (j > 0), ['decl', t, [d]])
        return True

    def share(self, b):
        """one variable for two"""
        ds = decls(b)
        c = [(x, y) for x in ds for y in ds if x[3] is not y[3] and x[2][1] == y[2][1] and x[3][0] == y[3][0] and not x[3][2] and not y[3][2] and not y[3][3]]
        if not c:
            return False
        x, y = self.r.choice(c)
        put(b, y[3][1], ['id', x[3][1]])
        y[2][2].remove(y[3])
        if not y[2][2]:
            y[0].remove(y[2])
        return True

    # ---- values with a name and without ----
    def name(self, b):
        e = self.pick(b, lambda e: not e[5] and e[4][0] not in ('id', 'comma', 'as') or e[4][0] == 'id' and not e[5] and self.r.random() < .15)
        if not e:
            return False
        L, i, hold, at, v, _ = e
        self.n += 1
        n = f'v{self.n}_{self.r.randrange(1000)}'
        if v[0] == 'num':
            t = self.r.choice(['s32', 'u32', 'BOOL', 'long'])
        else:
            t = self.r.choices([f'__typeof__({csyntax.x(v)})', 's32', 'u32', 'long', 'bool', 'same_enum'], [12, 2, 2, 2, 1, 3])[0]
        if self.r.random() < .35:                       # wherever the same is said from here on
            for M in [L]:
                for q in M[i:]:
                    self.same(q, v, ['id', n])
        else:
            hold[at] = ['id', n]
        if L[i][0] == 'label':
            return False
        j = max(0, i - self.r.choice([0, 0, 0, 1, 2]))
        L.insert(j, ['decl', t, [['', n, '', v]]])
        return True

    def same(self, node, v, new):
        for i, q in enumerate(node):
            if isinstance(q, list):
                if q == v and not (node[0] == 'as' and i == 2) and node[0] != 'post' and not (node[0] == 'un' and node[1] in ('&', '++', '--')):
                    node[i] = new
                else:
                    self.same(q, v, new)

    def place(self, b):
        """a pointer to a field"""
        e = self.pick(b, lambda e: e[4][0] in ('mem', 'idx') and e[2][0] != 'mem')
        if not e:
            return False
        L, i, hold, at, v, _ = e
        self.n += 1
        n = f'p{self.n}_{self.r.randrange(1000)}'
        hold[at] = ['un', '*', ['id', n]]
        L.insert(i, ['decl', f'__typeof__(&{csyntax.x(v, 15)})', [['', n, '', ['un', '&', v]]]])
        return True

    def unname(self, b):
        c = []
        for L, i, s, d in decls(b):
            if d[3] and not d[2] and not (d[3][0] == 'id' and d[3][1][:1] == '{') and uses(b, d[1]) <= 3:
                c.append((L, s, d))
        if not c:
            return False
        L, s, d = self.r.choice(c)
        s[2].remove(d)
        if not s[2]:
            L.remove(s)
        put(b, d[1], d[3])
        return True

    # ---- expressions ----
    def commute(self, b):
        e = self.pick(b, lambda e: e[4][0] == 'bin' and e[4][1] in ('+', '*', '&', '|', '^', '==', '!=', '<', '>', '<=', '>='))
        if not e:
            return False
        v = e[4]
        v[1], v[2], v[3] = SWAP.get(v[1], v[1]), v[3], v[2]
        return True

    def regroup(self, b):
        e = self.pick(b, lambda e: e[4][0] == 'bin' and e[4][1] in ('+', '-', '*', '|', '&') and any(q[0] == 'bin' and q[1] in ('+', '-') + (e[4][1],) for q in e[4][2:]))
        if not e:
            return False
        v = e[4]
        if v[2][0] == 'bin' and v[2][1] in ('+', '-') and v[1] in ('+', '-'):      # (a ± b) ± c
            a, o1, m, o2, c = v[2][2], v[2][1], v[2][3], v[1], v[3]
            if self.r.random() < .5:
                v[1:] = [o1, ['bin', o2, a, c], m]
            else:
                v[1:] = [o1, a, ['bin', '+' if o1 == o2 else '-', m, c]]
            return True
        if v[3][0] == 'bin' and v[3][1] == v[1] and v[1] != '-':
            v[1:] = [v[1], ['bin', v[1], v[2], v[3][2]], v[3][3]]
            return True
        return False

    def compound(self, b):
        e = self.pick(b, lambda e: e[4][0] in ('as', 'post') or e[4][0] == 'un' and e[4][1] in ('++', '--'))
        if not e:
            return False
        L, i, hold, at, v, _ = e
        cp = csyntax.copy(v[2]) if v[0] != 'as' else csyntax.copy(v[2])
        if v[0] == 'as' and v[1] != '=':
            q = ['bin', v[1][:-1], cp, v[3]]
            if q[1] in ('+', '*', '&', '|', '^') and self.r.random() < .5:
                q[2], q[3] = q[3], q[2]
            hold[at] = ['as', '=', v[2], q]
            return True
        if v[0] == 'as' and v[3][0] == 'bin' and v[3][1] in ('+', '-', '*', '&', '|', '^', '<<', '>>'):
            if v[3][2] == v[2]:
                hold[at] = ['as', v[3][1] + '=', v[2], v[3][3]]
            elif L[i] is hold:                          # a = b + c in two steps
                k = self.r.choice([2, 3]) if v[3][1] in ('+', '*', '&', '|', '^') else 2
                hold[at] = ['as', '=', v[2], v[3][k]]
                L.insert(i + 1, ['expr', ['as', v[3][1] + '=', cp, v[3][5 - k]]])
            else:
                return False
            return True
        if v[0] in ('post', 'un'):
            hold[at] = self.r.choice([['as', v[1][0] + '=', v[2], ['num', '1']], ['un', v[1], v[2]], ['post', v[1], v[2]], ['as', '=', v[2], ['bin', v[1][0], cp, ['num', '1']]]])
            return True
        return False

    def cast(self, b):
        e = self.pick(b, lambda e: not e[5])
        if not e:
            return False
        _, _, hold, at, v, _ = e
        if v[0] == 'cast' and '*' not in v[1] and self.r.random() < .7:
            hold[at] = v[2] if self.r.random() < .5 else ['cast', self.r.choice(INTS), v[2]]
        else:
            hold[at] = ['cast', self.r.choices(INTS, [8, 8, 6, 2, 3, 1, 1, 3, 3, 2, 1, 6])[0], v]
        return True

    def through(self, b):
        """through a small inline function"""
        e = self.pick(b, lambda e: not e[5] and e[4][0] not in ('num', 'comma', 'as'))
        if not e:
            return False
        if e[4][0] in ('mem', 'idx') and self.r.random() < .5:
            e[2][e[3]] = ['call', ['id', self.r.choice(['same_read', 'same_read', 'same_kind'])], [e[4]]]
            return True
        two = {'==': 'same_eq', '!=': 'same_ne', '+': 'same_add', '-': 'same_sub', '*': 'same_mul'}
        change = {'+': 'same_plus', '-': 'same_less', '|': 'same_or', '&': 'same_and', '>>': 'same_shr', '<<': 'same_shl'}
        if e[4][0] == 'bin' and e[4][1] in change and self.r.random() < .5:
            e[2][e[3]] = ['call', ['id', change[e[4][1]]], [e[4][2], e[4][3]]]
            return True
        if e[4][0] == 'bin' and e[4][1] in two and self.r.random() < .6:
            e[2][e[3]] = ['call', ['id', two[e[4][1]]], [e[4][2], e[4][3]]]
            return True
        e[2][e[3]] = ['call', ['id', self.r.choice(['same_s32', 'same_u32', 'same_long', 'same_bool'])], [e[4]]]
        return True

    def form(self, b):
        """other ways to write one thing"""
        e = self.pick(b, lambda e: e[4][0] in ('idx', 'num', 'bin', 'un', 'tern', 'id'))
        if not e:
            return False
        L, i, hold, at, v, lv = e
        k = v[0]
        if k == 'idx':
            hold[at] = ['un', '*', self.r.choice([['bin', '+', v[1], v[2]], ['bin', '+', v[2], v[1]]])]
        elif k == 'un' and v[1] == '*' and v[2][0] == 'bin' and v[2][1] == '+':
            hold[at] = ['idx', v[2][2], v[2][3]]
        elif k == 'un' and v[1] == '&' and v[2][0] == 'idx':
            hold[at] = ['bin', '+', v[2][1], v[2][2]]
        elif k == 'un' and v[1] == '!':
            hold[at] = self.r.choice([['bin', '==', v[2], ['num', '0']], ['bin', '==', v[2], ['id', 'FALSE']], negate(v[2])])
        elif k == 'bin' and v[1] in ('==', '!=') and v[3] in (['num', '0'], ['id', 'NULL'], ['id', 'FALSE']):
            hold[at] = v[2] if v[1] == '!=' else ['un', '!', v[2]]
        elif k == 'bin' and v[1] == '<<' and v[3][0] == 'num' and v[3][1].isdigit():
            hold[at] = ['bin', '*', v[2], ['num', str(1 << int(v[3][1]))]]
        elif k == 'bin' and v[1] == '*' and v[3][0] == 'num' and v[3][1].isdigit() and bin(int(v[3][1])).count('1') == 1:
            hold[at] = ['bin', '<<', v[2], ['num', str(int(v[3][1]).bit_length() - 1)]]
        elif k == 'bin' and v[1] in ('<', '>=', '>', '<=') and v[3][0] == 'num' and v[3][1].isdigit():
            n = int(v[3][1])
            v[1], v[3] = {'<': ('<=', n - 1), '>=': ('>', n - 1), '>': ('>=', n + 1), '<=': ('<', n + 1)}[v[1]][0], ['num', str({'<': n - 1, '>=': n - 1, '>': n + 1, '<=': n + 1}[v[1]])]
        elif k == 'bin' and v[1] == '-' and v[3][0] != 'num':
            hold[at] = ['bin', '+', ['un', '-', v[3]], v[2]]
        elif k == 'tern' and self.r.random() < .5:
            hold[at] = ['tern', negate(v[1]), v[3], v[2]]
        elif k == 'id' and v[1] in ('TRUE', 'FALSE', 'NULL'):
            hold[at] = ['num', '1' if v[1] == 'TRUE' else '0']
        elif k == 'bin' and v[1] in NOT and hold[0] != 'un':
            hold[at] = ['un', '!', negate(v)]
        else:
            return False
        return True

    # ---- the shape ----
    def turn(self, b):
        """an if the other way round"""
        c = [s for L in lists(b) for s in L if s[0] == 'if' and s[3] and s[3][0] == 'block']
        if not c:
            return False
        s = self.r.choice(c)
        s[1], s[2], s[3] = negate(s[1]), s[3], s[2]
        return True

    def nest(self, b):
        """a && b as one if in another, or two ifs as one; and what follows a way out as its else"""
        c = [(L, i) for L in lists(b) for i, s in enumerate(L) if s[0] == 'if']
        if not c:
            return False
        L, i = self.r.choice(c)
        s = L[i]
        leaves = s[2][1] and s[2][1][-1][0] in ('return', 'break', 'continue')
        o = []
        if not s[3] and s[1][0] == 'bin' and s[1][1] == '&&':
            o.append('part')
        if not s[3] and len(s[2][1]) == 1 and s[2][1][0][0] == 'if' and not s[2][1][0][3]:
            o.append('join')
        if leaves and s[3]:
            o.append('free')
        if leaves and not s[3] and i + 1 < len(L):
            o.append('else')
        if not s[3]:
            o.append('skip')
        if not o:
            return False
        o = self.r.choice(o)
        if o == 'part':
            s[2] = ['block', [['if', s[1][3], s[2], None]]]
            s[1] = s[1][2]
        elif o == 'join':
            q = s[2][1][0]
            s[1], s[2] = ['bin', '&&', s[1], q[1]], q[2]
        elif o == 'free':
            L[i + 1:i + 1] = s[3][1] if s[3][0] == 'block' else [s[3]]
            s[3] = None
        elif o == 'else':
            s[3] = ['block', L[i + 1:]]
            del L[i + 1:]
        else:
            s[1], s[2], s[3] = negate(s[1]), ['block', []], s[2]
        return True

    def choose(self, b):
        """if and else against ? :"""
        c = []
        for L in lists(b):
            for i, s in enumerate(L):
                if s[0] == 'if' and s[3] and s[3][0] == 'block' and all(len(q[1]) == 1 and q[1][0][0] == 'expr' and q[1][0][1][0] == 'as' and q[1][0][1][1] == '=' for q in s[2:4]) \
                        and s[2][1][0][1][2] == s[3][1][0][1][2]:
                    c.append((L, i, 0))
                if s[0] == 'expr' and s[1][0] == 'as' and s[1][1] == '=' and (s[1][3][0] == 'tern' or s[1][3][0] == 'bin' and s[1][3][1] in tuple(NOT) + ('&&', '||') or s[1][3][0] == 'un' and s[1][3][1] == '!'):
                    c.append((L, i, 1))
                if s[0] == 'if' and not s[3] and i and len(s[2][1]) == 1 and s[2][1][0][0] == 'expr' and s[2][1][0][1][0] == 'as' and L[i - 1][0] == 'expr' \
                        and L[i - 1][1][0] == 'as' and L[i - 1][1][2] == s[2][1][0][1][2]:
                    c.append((L, i, 2))
        if not c:
            return False
        L, i, k = self.r.choice(c)
        s = L[i]
        if k == 0:
            p, q = s[2][1][0][1], s[3][1][0][1]
            if self.r.random() < .5:
                L[i] = ['expr', ['as', '=', p[2], ['tern', s[1], p[3], q[3]]]]
            else:
                L[i:i + 1] = [['expr', q], ['if', s[1], s[2], None]]
        elif k == 1:
            v, e = s[1][2], s[1][3]
            c, p, q = (e[1], e[2], e[3]) if e[0] == 'tern' else (e, ['id', 'TRUE'], ['id', 'FALSE'])
            put_ = lambda z: ['expr', ['as', '=', csyntax.copy(v), z]]  # noqa: E731
            L[i:i + 1] = self.r.choice([[['if', c, ['block', [put_(p)]], ['block', [put_(q)]]]], [put_(q), ['if', c, ['block', [put_(p)]], None]], [put_(p), ['if', negate(c), ['block', [put_(q)]], None]]])
        else:
            s[3] = ['block', [L.pop(i - 1)]]
        return True

    def loop(self, b):
        c = [(L, i) for L in lists(b) for i, s in enumerate(L) if s[0] in ('for', 'while', 'do')]
        if not c:
            return False
        L, i = self.r.choice(c)
        s = L[i]
        if s[0] == 'for':
            k = self.r.randrange(3)
            if k == 0 and s[1][0] != 'empty':
                L.insert(i, s[1])
                s[1] = ['empty']
            elif k == 1 and s[3]:
                s[4][1].append(['expr', s[3]])
                s[3] = None
            elif k == 2 and s[2]:
                L[i:i + 1] = ([s[1]] if s[1][0] != 'empty' else []) + [['while', s[2], ['block', s[4][1] + ([['expr', s[3]]] if s[3] else [])]]]
            else:
                return False
        elif s[0] == 'while':
            k = self.r.randrange(3)
            if k == 0:
                L[i] = ['if', s[1], ['block', [['do', csyntax.copy(s[1]), s[2]]]], None]
            elif k == 1 and i and L[i - 1][0] == 'expr' and s[2][1] and s[2][1][-1][0] == 'expr':
                L[i - 1:i + 1] = [['for', L[i - 1], s[1], s[2][1].pop()[1], s[2]]]
            else:
                L[i] = ['do', s[1], s[2]]
        else:
            L[i] = ['while', s[1], s[2]]
        return True

    def chain(self, b):
        """a = b = 0 against two statements"""
        c = []
        for L in lists(b):
            for i, s in enumerate(L):
                if s[0] == 'expr' and s[1][0] == 'as' and s[1][1] == '=':
                    if s[1][3][0] == 'as' and s[1][3][1] == '=':
                        c.append((L, i, 1))
                    elif i + 1 < len(L) and L[i + 1][0] == 'expr' and L[i + 1][1][0] == 'as' and L[i + 1][1][1] == '=' and L[i + 1][1][3] == s[1][3]:
                        c.append((L, i, 0))
        if not c:
            return False
        L, i, k = self.r.choice(c)
        if k:
            p = L[i][1]
            q = p[3]
            v = csyntax.copy(q[3]) if self.r.random() < .5 else csyntax.copy(q[2])
            L[i:i + 1] = [['expr', q], ['expr', ['as', '=', p[2], v]]]
        else:
            p, q = L[i][1], L[i + 1][1]
            if self.r.random() < .5:
                p, q = q, p
            L[i:i + 2] = [['expr', ['as', '=', p[2], q]]]
        return True

    def wrap(self, b):
        """a block of its own round some statements"""
        L, i = self.spot(b, 2)
        if L is None or L[i][0] in ('decl', 'label'):
            return False
        n = self.r.randrange(1, 4)
        q = ['block', L[i:i + n]]
        if any(z[0] in ('decl', 'label', 'break', 'continue') for z in q[1]):
            return False
        L[i:i + n] = [q if self.r.random() < .5 else ['do', ['num', '0'], q]]
        return True

    def unwrap(self, b):
        c = [(L, i) for L in lists(b) for i, s in enumerate(L) if s[0] == 'block' or s[0] == 'do' and s[1] == ['num', '0']]
        if not c:
            return False
        L, i = self.r.choice(c)
        L[i:i + 1] = L[i][1] if L[i][0] == 'block' else L[i][2][1]
        return True

    def twice(self, b):
        """a copy of a variable"""
        ds = [x for x in decls(b) if not x[3][2]]
        if not ds:
            return False
        L, i, s, d = self.r.choice(ds)
        c = [(M, j) for M in lists(b) for j, q in enumerate(M) if q is not s and uses(q, d[1]) and q[0] != 'decl']
        if not c:
            return False
        M, j = self.r.choice(c)
        self.n += 1
        n = f'c{self.n}_{self.r.randrange(1000)}'
        for q in M[j:]:
            put(q, d[1], ['id', n])
        M.insert(j, ['decl', s[1], [[d[0], n, '', ['id', d[1]]]]])
        return True

    def forward(self, b):
        """behind `a = b`, the one said for the other"""
        c = []
        for L in lists(b):
            for i, s in enumerate(L[:-1]):
                if s[0] == 'expr' and s[1][0] == 'as' and s[1][1] == '=':
                    c.append((L, i, s[1][2], s[1][3]))
                elif s[0] == 'decl':
                    c += [(L, i, ['id', d[1]], d[3]) for d in s[2] if d[3]]
        if not c:
            return False
        L, i, p, q = self.r.choice(c)
        if self.r.random() < .5:
            p, q = q, p
        found = []
        names = {e[1] for e in self.names([p, q])}
        for j in range(i + 1, min(len(L), i + 9)):
            if any(self.writes(L[j], n) for n in names):        # from here on the two may differ
                break
            self.find(L[j], q, found)
        if not found:
            return False
        for h, k in found if self.r.random() < .4 else [self.r.choice(found)]:
            h[k] = csyntax.copy(p)
        return True

    def names(self, node):
        if node[:1] == ['id']:
            return [node]
        return [x for q in node if isinstance(q, list) for x in self.names(q)]

    def writes(self, node, n):
        """is the variable set anywhere in here, or its address given away?"""
        if node[:1] in (['as'], ['post'], ['un']) and (node[0] != 'un' or node[1] in ('&', '++', '--')) and ['id', n] in node[1:]:
            return True
        return any(self.writes(q, n) for q in node if isinstance(q, list))

    def find(self, node, v, out):
        for i, q in enumerate(node):
            if isinstance(q, list):
                if q == v and not (node[0] == 'as' and i == 2) and node[0] != 'post' and not (node[0] == 'un' and node[1] in ('&', '++', '--')):
                    out.append((node, i))
                else:
                    self.find(q, v, out)

    def inside(self, b):
        """a value given in the statement that uses it: f(a = b), if ((a = b) ...), or taken out of there"""
        c = []
        for L in lists(b):
            for i, s in enumerate(L[:-1]):
                if s[0] == 'expr' and s[1][0] == 'as' and L[i + 1][0] in ('expr', 'if', 'return', 'switch', 'decl'):
                    c += [(L, i, e) for e in own(L[i + 1]) if e[2] == s[1][2] and not e[3]]
        o = [e for e in all_expr(b) if e[4][0] == 'as' and e[2] is not e[0][e[1]]]
        if o and (not c or self.r.random() < .5):
            L, i, h, k, v, _ = self.r.choice(o)
            if L[i][0] in ('while', 'do', 'for', 'label'):
                return False
            h[k] = csyntax.copy(v[2])
            L.insert(i, ['expr', v])
            return True
        if not c:
            return False
        L, i, (h, k, v, _) = self.r.choice(c)
        h[k] = L[i][1]
        del L[i]
        return True

    KINDS = [forward, inside, swap, move, in_out, split, order, up_down, kind, share, name, place, unname, commute, regroup, compound, cast, through, through, form, turn, nest, choose, loop, chain, wrap, unwrap, twice]
    ODDS = [6, 3, 10, 8, 1, 7, 9, 5, 9, 2, 12, 3, 6, 8, 4, 6, 6, 2, 4, 6, 4, 4, 5, 3, 4, 1, 1, 3]
