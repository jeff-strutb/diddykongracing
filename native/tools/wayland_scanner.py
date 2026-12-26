#!/usr/bin/env python3
"""wayland_scanner.py: wayland-scanner's two outputs for a client, for building SDL 3's
Wayland driver on a system without that tool (tools/linux_sdl.sh).

    wayland_scanner.py --version
    wayland_scanner.py client-header PROTOCOL.xml OUT.h
    wayland_scanner.py private-code  PROTOCOL.xml OUT.c

What is written calls nothing newer than libwayland 1.18 has."""
import sys
import xml.etree.ElementTree as ET

VERSION = "1.18.0"
C_TYPE = {"int": "int32_t ", "uint": "uint32_t ", "fixed": "wl_fixed_t ", "string": "const char *",
          "array": "struct wl_array *", "fd": "int32_t "}
SIGNATURE = {"int": "i", "uint": "u", "fixed": "f", "string": "s", "object": "o", "new_id": "n", "array": "a", "fd": "h"}


def c_type(arg):
    if arg.get("type") in ("object", "new_id"):
        name = arg.get("interface")
        return "struct %s *" % name if name else "void *"
    return C_TYPE[arg.get("type")]


def nameless(arg):
    """a new object of an interface named in the call (wl_registry.bind)"""
    return arg.get("type") == "new_id" and not arg.get("interface")


def signature(msg):
    out = msg.get("since", "1")
    out = "" if out == "1" else out
    for a in msg.findall("arg"):
        out += "?" if a.get("allow-null") == "true" else ""
        out += "sun" if nameless(a) else SIGNATURE[a.get("type")]
    return out


def interfaces_used(iface):
    """every interface its messages name"""
    return {a.get("interface") for a in iface.iter("arg") if a.get("interface")}


def enum(iface, e, out):
    name = "%s_%s" % (iface.get("name"), e.get("name"))
    guard = name.upper() + "_ENUM"
    out.append("#ifndef %s\n#define %s\nenum %s {" % (guard, guard, name))
    for x in e.findall("entry"):
        out.append("\t%s = %s," % (("%s_%s" % (name, x.get("name"))).upper(), x.get("value")))
    out.append("};\n#endif /* %s */\n" % guard)


def request(name, r, out):
    """the inline function that sends it"""
    made = next((a for a in r.findall("arg") if a.get("type") == "new_id"), None)
    params, sent = ["struct %s *%s" % (name, name)], []
    for a in r.findall("arg"):
        if a is not made:
            params.append(c_type(a) + a.get("name"))
            sent.append(a.get("name"))
        elif nameless(a):
            params += ["const struct wl_interface *interface", "uint32_t version"]
            sent += ["interface->name", "version", "NULL"]
        else:
            sent.append("NULL")
    returns = "void " if made is None else c_type(made)
    head = "(struct wl_proxy *) %s, %s" % (name, ("%s_%s" % (name, r.get("name"))).upper())
    tail = "".join(", " + s for s in sent)
    out.append("static inline %s\n%s_%s(%s)\n{" % (returns, name, r.get("name"), ", ".join(params)))
    if made is None:
        out.append("\twl_proxy_marshal(%s%s);" % (head, tail))
    elif nameless(made):
        out.append("\treturn (void *) wl_proxy_marshal_constructor_versioned(%s, interface, version%s);" % (head, tail))
    else:
        out.append("\treturn (%s) wl_proxy_marshal_constructor(%s, &%s_interface%s);" % (returns, head, made.get("interface"), tail))
    if r.get("type") == "destructor":
        out.append("\twl_proxy_destroy((struct wl_proxy *) %s);" % name)
    out.append("}\n")


def header(root):
    ifaces = root.findall("interface")
    guard = root.get("name").upper() + "_CLIENT_PROTOCOL_H"
    out = ["#ifndef %s\n#define %s\n" % (guard, guard),
           '#include <stdint.h>\n#include <stddef.h>\n#include "wayland-client.h"\n',
           '#ifdef  __cplusplus\nextern "C" {\n#endif\n']
    names = set()
    for i in ifaces:
        names |= {i.get("name")} | interfaces_used(i)
    out += ["struct %s;" % n for n in sorted(names)] + [""]
    out += ["extern const struct wl_interface %s_interface;" % i.get("name") for i in ifaces] + [""]
    for i in ifaces:
        name = i.get("name")
        requests, events = i.findall("request"), i.findall("event")
        for e in i.findall("enum"):
            enum(i, e, out)
        if events:
            out.append("struct %s_listener {" % name)
            for e in events:
                args = "".join(", " + c_type(a) + a.get("name") for a in e.findall("arg"))
                out.append("\tvoid (*%s)(void *data, struct %s *%s%s);" % (e.get("name"), name, name, args))
            out.append("};\n")
            out.append("static inline int\n%s_add_listener(struct %s *%s, const struct %s_listener *listener, void *data)\n{\n"
                       "\treturn wl_proxy_add_listener((struct wl_proxy *) %s, (void (**)(void)) listener, data);\n}\n"
                       % (name, name, name, name, name))
        for k, r in enumerate(requests):
            out.append("#define %s %d" % (("%s_%s" % (name, r.get("name"))).upper(), k))
        for m in events + requests:
            out.append("#define %s_SINCE_VERSION %s" % (("%s_%s" % (name, m.get("name"))).upper(), m.get("since", "1")))
        out.append("")
        for returns, what, more, call in (("void", "set_user_data", ", void *user_data", ", user_data"),
                                          ("void *", "get_user_data", "", ""), ("uint32_t", "get_version", "", "")):
            out.append("static inline %s\n%s_%s(struct %s *%s%s)\n{\n\t%swl_proxy_%s((struct wl_proxy *) %s%s);\n}\n"
                       % (returns, name, what, name, name, more, "" if returns == "void" else "return ", what, name, call))
        if name != "wl_display" and not any(r.get("name") == "destroy" for r in requests):
            out.append("static inline void\n%s_destroy(struct %s *%s)\n{\n\twl_proxy_destroy((struct wl_proxy *) %s);\n}\n"
                       % (name, name, name, name))
        for r in requests:
            request(name, r, out)
    out.append("#ifdef  __cplusplus\n}\n#endif\n\n#endif")
    return "\n".join(out) + "\n"


def code(root):
    ifaces = root.findall("interface")
    table = root.get("name") + "_types"
    out = ['#include <stdlib.h>\n#include <stdint.h>\n#include "wayland-util.h"\n']
    own = {i.get("name") for i in ifaces}
    used = set()
    for i in ifaces:
        used |= interfaces_used(i)
    out += ["extern const struct wl_interface %s_interface;" % n for n in sorted(used - own)]
    out += ['extern const struct wl_interface %s_interface __attribute__ ((visibility("hidden")));' % n for n in sorted(own)]
    # the arguments' interfaces: first a run of none, shared by the messages that name none
    messages = [m for i in ifaces for m in i.findall("request") + i.findall("event")]
    run = max([sum(3 if nameless(a) else 1 for a in m.findall("arg")) for m in messages] + [1])
    types, place = ["NULL"] * run, {}
    for m in messages:
        args = m.findall("arg")
        place[m] = 0
        if any(a.get("interface") for a in args if a.get("type") in ("object", "new_id")):
            place[m] = len(types)
            types += ["&%s_interface" % a.get("interface") if a.get("interface") else "NULL" for a in args]
    out.append("\nstatic const struct wl_interface *%s[] = {" % table)
    out += ["\t%s," % t for t in types] + ["};\n"]
    for i in ifaces:
        name = i.get("name")
        lists = []
        for kind in ("request", "event"):
            ms = i.findall(kind)
            if ms:
                out.append("static const struct wl_message %s_%ss[] = {" % (name, kind))
                out += ['\t{ "%s", "%s", %s + %d },' % (m.get("name"), signature(m), table, place[m]) for m in ms]
                out.append("};\n")
            lists.append("%d, %s" % (len(ms), "%s_%ss" % (name, kind) if ms else "NULL"))
        out.append('const struct wl_interface %s_interface = {\n\t"%s", %s,\n\t%s,\n\t%s,\n};\n'
                   % (name, name, i.get("version"), lists[0], lists[1]))
    return "\n".join(out)


def main():
    if len(sys.argv) == 2 and sys.argv[1] in ("--version", "-v"):
        print("wayland-scanner " + VERSION, file=sys.stderr)
        return 0
    if len(sys.argv) != 4 or sys.argv[1] not in ("client-header", "private-code"):
        print(__doc__, file=sys.stderr)
        return 1
    root = ET.parse(sys.argv[2]).getroot()
    with open(sys.argv[3], "w") as f:
        f.write(header(root) if sys.argv[1] == "client-header" else code(root))
    return 0


sys.exit(main())
