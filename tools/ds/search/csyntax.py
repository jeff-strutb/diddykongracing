"""A small reader and writer for the C of one function: enough to move its parts about. What it does not understand it keeps as text."""
import glob
import os
import re

TOK = re.compile(r'''\s+|(?P<s>L?"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|(?P<n>0[xX][0-9a-fA-F]+[uUlL]*|\d+\.?\d*(?:[eE][+-]?\d+)?[fFuUlL]*|\.\d+[fF]?)|(?P<i>[A-Za-z_]\w*)|(?P<o><<=|>>=|\.\.\.|->\*|\.\*|->|\+\+|--|<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%&|^]=|::|[-+*/%&|^~!<>=?:;,.(){}\[\]#])''')
BASIC = set('void char short int long float double signed unsigned bool _Bool const volatile struct union enum static register extern inline'.split())
BIN = {'||': 1, '&&': 2, '|': 3, '^': 4, '&': 5, '==': 6, '!=': 6, '<': 7, '>': 7, '<=': 7, '>=': 7, '<<': 8, '>>': 8, '+': 9, '-': 9, '*': 10, '/': 10, '%': 10, '.*': 11, '->*': 11}
ASSIGN = {'=', '+=', '-=', '*=', '/=', '%=', '&=', '|=', '^=', '<<=', '>>='}


class No(Exception):
    pass


def strip(t):
    """comments become blanks, so that places stay the same"""
    return re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"', lambda m: m.group() if m.group()[0] == '"' else re.sub(r'[^\n]', ' ', m.group()), t, flags=re.S)


def tokens(t):
    t = re.sub(r'\basm\s*\{[^}]*\}', lambda m: re.sub(r'(?<![;{\s])\s*\n\s*(?!\})', '; ', m.group()), t)
    out, i = [], 0
    while i < len(t):
        m = TOK.match(t, i)
        if not m:
            raise No(f'character {t[i]!r}')
        i = m.end()
        if m.lastgroup:
            out.append((m.lastgroup, m.group()))
    return out


def type_names(texts):
    out = set('s8 u8 s16 u16 s32 u32 s64 u64 f32 BOOL fx32 fx16 size_t'.split())
    for t in texts:
        t = strip(t)
        out |= set(re.findall(r'\b(?:struct|union|enum|class)\s+([A-Za-z_]\w*)', t))
        out |= set(re.findall(r'\btypedef\b[^;{}]*?\b(\w+)\s*(?:\[[^\]]*\]\s*)*;', t))
        out |= set(re.findall(r'\btypedef\b[^;{}]*\(\s*(?:\w+\s*::\s*)?\*\s*(\w+)\s*\)', t))
        out |= set(re.findall(r'\}\s*\**(\w+)(?:\s*,\s*\*?\w+)*\s*;', t))
    return out


class Parser:
    def __init__(self, toks, types):
        self.t, self.i, self.types = toks, 0, types

    def p(self, k=0):
        return self.t[self.i + k][1] if self.i + k < len(self.t) else ''

    def kind(self, k=0):
        return self.t[self.i + k][0] if self.i + k < len(self.t) else ''

    def eat(self, x=None):
        v = self.p()
        if x is not None and v != x or not v:
            raise No(f'{x} wanted, {v!r} found at {self.i}')
        self.i += 1
        return v

    def is_type(self, k=0):
        return self.kind(k) == 'i' and (self.p(k) in BASIC or self.p(k) in self.types)

    # ---- expressions: lists, the kind first ----
    def expr(self):
        a = self.assign()
        while self.p() == ',':
            self.eat()
            a = ['comma', a, self.assign()]
        return a

    def assign(self):
        a = self.tern()
        if self.p() in ASSIGN:
            return ['as', self.eat(), a, self.assign()]
        return a

    def tern(self):
        c = self.binary(1)
        if self.p() == '?':
            self.eat()
            a = self.expr()
            self.eat(':')
            return ['tern', c, a, self.assign()]
        return c

    def binary(self, least):
        a = self.unary()
        while BIN.get(self.p(), 0) >= least:
            op = self.eat()
            a = ['bin', op, a, self.binary(BIN[op] + 1)]
        return a

    def type_text(self, end=')'):
        """the words of a type up to the bracket that closes it"""
        out, d = [], 0
        while not (self.p() == end and d == 0):
            v = self.eat()
            d += (v in '([') - (v in ')]')
            if v in (';', '{', '}'):
                raise No('a type')
            out.append(v)
        return ' '.join(out)

    def unary(self):
        v = self.p()
        if v in ('-', '+', '!', '~', '*', '&', '++', '--') and self.kind() == 'o':
            self.eat()
            return ['un', v, self.unary()]
        if v == '&' :
            raise No('address')
        if v == 'sizeof':
            self.eat()
            if self.p() == '(' and self.is_type(1):
                self.eat()
                t = self.type_text()
                self.eat(')')
                return ['id', f'sizeof({t})']
            return ['un', 'sizeof ', self.unary()]
        if v == '(' and self.is_type(1):
            self.eat()
            t = self.type_text()
            self.eat(')')
            return ['cast', t, self.unary()]
        return self.postfix()

    def postfix(self):
        k, v = self.kind(), self.p()
        if v == '(':
            self.eat()
            a = self.expr()
            self.eat(')')
        elif k == 'n':
            a = ['num', self.eat()]
        elif k == 's':
            a = ['id', self.eat()]
            while self.kind() == 's':
                a[1] += ' ' + self.eat()
        elif k == 'i':
            a = ['id', self.eat()]
            while self.p() == '::':
                a[1] += self.eat() + self.eat()
        else:
            raise No(f'{v!r}')
        while True:
            v = self.p()
            if v == '(':
                self.eat()
                args = []
                while self.p() != ')':
                    if self.is_type() and self.p(1) not in ('(', ')', ',') or args and self.p() == ')':
                        raise No('a type as an argument')
                    args.append(self.assign())
                    if self.p() == ',':
                        self.eat()
                self.eat(')')
                a = ['call', a, args]
            elif v == '[':
                self.eat()
                a = ['idx', a, self.expr()]
                self.eat(']')
            elif v in ('.', '->'):
                self.eat()
                a = ['mem', v, a, self.eat()]
            elif v in ('++', '--'):
                a = ['post', self.eat(), a]
            else:
                return a

    # ---- statements ----
    def block(self):
        self.eat('{')
        out = []
        while self.p() != '}':
            out.append(self.statement())
        self.eat('}')
        return ['block', out]

    def raw(self):
        """up to the end of the statement, as it stands"""
        a, d = self.i, 0
        while True:
            v = self.eat()
            d += (v in ('(', '{', '[')) - (v in (')', '}', ']'))
            if d == 0 and (v == ';' or v == '}' and self.p() != ';' and self.p() not in (',', ')', '=')):
                break
        return ['raw', ' '.join(x[1] for x in self.t[a:self.i])]

    def declaration(self):
        a = self.i
        if not self.is_type() or self.p() in ('static', 'extern'):
            return None
        try:
            base = []
            if self.p() in ('struct', 'union', 'enum') and self.p(2) == '{' or self.p(1) == '{':
                raise No('a structure')
            while self.p() in BASIC or not base or base[-1] in ('struct', 'union', 'enum') or base == ['const']:
                base.append(self.eat())
                if self.p() in ('*', '(') or self.kind() != 'i':
                    break
                if not self.p() in BASIC and self.p(1) in ('=', ';', ',', '['):
                    break
            out = []
            while True:
                stars = ''
                while self.p() in ('*', 'const'):
                    stars += self.eat() + (' ' if stars == 'const' else '')
                if self.kind() != 'i' or self.is_type() and self.p(1) not in ('=', ';', ',', '['):
                    raise No('a name')
                name, arr, init = self.eat(), '', None
                while self.p() == '[':
                    self.eat()
                    arr += '[' + self.type_text(']') + ']'
                    self.eat(']')
                if self.p() == '=':
                    self.eat()
                    if self.p() == '{':
                        j, d = self.i, 0
                        while True:
                            v = self.eat()
                            d += (v == '{') - (v == '}')
                            if not d:
                                break
                        init = ['id', ' '.join(x[1] for x in self.t[j:self.i])]
                    else:
                        init = self.assign()
                out.append([stars, name, arr, init])
                if self.p() != ',':
                    break
                self.eat()
            self.eat(';')
            return ['decl', ' '.join(base), out]
        except No:
            self.i = a
            return None

    def statement(self):
        a, v = self.i, self.p()
        if v == '{':
            return self.block()
        if v == ';':
            self.eat()
            return ['empty']
        try:
            if v == 'if':
                self.eat(); self.eat('(')
                c = self.expr()
                self.eat(')')
                x, y = self.statement(), None
                if self.p() == 'else':
                    self.eat()
                    y = self.statement()
                return ['if', c, x, y]
            if v in ('while', 'switch'):
                self.eat(); self.eat('(')
                c = self.expr()
                self.eat(')')
                return [v, c, self.statement()]
            if v == 'do':
                self.eat()
                b = self.statement()
                self.eat('while'); self.eat('(')
                c = self.expr()
                self.eat(')'); self.eat(';')
                return ['do', c, b]
            if v == 'for':
                self.eat(); self.eat('(')
                s = self.declaration()
                if not s:
                    s = ['empty'] if self.p() == ';' else ['expr', self.expr()]
                    self.eat(';')
                c = None if self.p() == ';' else self.expr()
                self.eat(';')
                n = None if self.p() == ')' else self.expr()
                self.eat(')')
                return ['for', s, c, n, self.statement()]
            if v == 'return':
                self.eat()
                e = None if self.p() == ';' else self.expr()
                self.eat(';')
                return ['return', e]
            if v in ('break', 'continue'):
                self.eat(); self.eat(';')
                return [v]
            if v in ('case', 'default'):
                while self.p() != ':' or False:
                    self.eat()
                self.eat(':')
                return ['label', ' '.join(x[1] for x in self.t[a:self.i])]
            if self.kind() == 'i' and self.p(1) == ':' and self.p(2) != ':':
                self.eat(); self.eat()
                return ['label', v + ':']
            if v in ('goto', 'asm', 'struct', 'typedef', 'static', 'extern', 'union', 'enum') and not (v == 'struct' and self.p(2) != '{'):
                return self.raw()
            d = self.declaration()
            if d:
                return d
            e = self.expr()
            self.eat(';')
            return ['expr', e]
        except No:
            self.i = a
            return self.raw()


# ---- writing ----
PREC = dict(comma=0, tern=1.5, un=12, cast=12, post=13, call=13, idx=13, mem=13, id=14, num=14)
PREC['as'] = 1


def prec(e):
    return BIN[e[1]] + 1.6 if e[0] == 'bin' else {'comma': 0, 'as': 1, 'tern': 1.5}.get(e[0], PREC[e[0]] + 2)


def x(e, least=0):
    k = e[0]
    if k in ('id', 'num'):
        s = e[1]
    elif k == 'bin':
        p, op = BIN[e[1]] + 1.6, e[1]
        mixed = lambda q: q[0] == 'bin' and (op in ('&&', '||', '&', '|', '^', '<<', '>>') and q[1] != op and BIN[q[1]] not in (6, 7) or op in ('&', '|', '^', '<<', '>>') and q[1] != op)  # noqa: E731
        a = x(e[2], p)
        b = x(e[3], p + .1)
        if mixed(e[2]) and a[0] != '(' or mixed(e[2]) and prec(e[2]) >= p:
            a = '(' + a + ')'
        if mixed(e[3]) and prec(e[3]) >= p + .1:
            b = '(' + b + ')'
        s = f'{a} {op} {b}'
    elif k == 'as':
        s = f'{x(e[2], 12)} {e[1]} {x(e[3], 1)}'
    elif k == 'comma':
        s = f'{x(e[1])}, {x(e[2], 1)}'
    elif k == 'tern':
        s = f'{x(e[1], 1.6)} ? {x(e[2], 1)} : {x(e[3], 1.5)}'
    elif k == 'un':
        b = x(e[2], 14)
        s = e[1] + (' ' if b[0] == e[1][0] and b[0] in '+-&' else '') + b
    elif k == 'cast':
        s = f'({e[1]}) {x(e[2], 14)}'
    elif k == 'post':
        s = x(e[2], 15) + e[1]
    elif k == 'call':
        s = x(e[1], 15) + '(' + ', '.join(x(a, 1) for a in e[2]) + ')'
    elif k == 'idx':
        s = f'{x(e[1], 15)}[{x(e[2])}]'
    elif k == 'mem':
        s = f'{x(e[2], 15)}{e[1]}{e[3]}'
    else:
        raise No(k)
    return f'({s})' if prec(e) < least else s


def decl(s):
    return s[1] + ' ' + ', '.join(f'{a}{n}{r}' + (f' = {x(i, 1)}' if i else '') for a, n, r, i in s[2])


def w(s, d=1):
    """-> lines"""
    t, k = '    ' * d, s[0]
    if k == 'block':
        return [t + '{'] + [y for q in s[1] for y in w(q, d + 1)] + [t + '}']
    body = lambda q: ([y for z in q[1] for y in w(z, d + 1)] if q[0] == 'block' else w(q, d + 1))  # noqa: E731
    if k == 'expr':
        return [t + x(s[1]) + ';']
    if k == 'decl':
        return [t + decl(s) + ';']
    if k == 'raw':
        return [t + s[1]]
    if k == 'empty':
        return [t + ';']
    if k == 'label':
        return ['    ' * (d - 1) + s[1]]
    if k == 'return':
        return [t + ('return ' + x(s[1]) if s[1] else 'return') + ';']
    if k in ('break', 'continue'):
        return [t + k + ';']
    if k == 'if':
        out = [f'{t}if ({x(s[1])}) {{'] + body(s[2])
        if s[3]:
            y = w(s[3], d)
            out += [f'{t}}} else ' + y[0].lstrip()] + y[1:] if s[3][0] == 'if' else [t + '} else {'] + body(s[3]) + [t + '}']
        else:
            out += [t + '}']
        return out
    if k in ('while', 'switch'):
        return [f'{t}{k} ({x(s[1])}) {{'] + body(s[2]) + [t + '}']
    if k == 'do':
        return [t + 'do {'] + body(s[2]) + [f'{t}}} while ({x(s[1])});']
    if k == 'for':
        a = decl(s[1]) if s[1][0] == 'decl' else x(s[1][1]) if s[1][0] == 'expr' else ''
        return [f'{t}for ({a}; {x(s[2]) if s[2] else ""}; {x(s[3]) if s[3] else ""}) {{'] + body(s[4]) + [t + '}']
    raise No(k)


def write(body):
    return '\n'.join(y for q in body[1] for y in w(q))


def headers(root):
    return [open(f, encoding='utf-8').read() for f in glob.glob(os.path.join(root, 'include', 'ds', '*.h'))]


def copy(n):
    return [copy(q) if isinstance(q, list) else q for q in n]
