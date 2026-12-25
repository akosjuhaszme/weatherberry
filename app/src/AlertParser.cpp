// SPDX-License-Identifier: MIT
#include "AlertParser.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <utility>
#ifdef __QNXNTO__
namespace std { using ::va_list; } // BB10's zlib.h wants std::va_list, its <cstdarg> lacks it
#endif
#include <zlib.h>

namespace {

typedef std::pair<std::string, std::string> Attr;

struct Node {
    std::string name;
    std::vector<Attr> attrs;
    std::string text;
    std::vector<int> kids;
    size_t begin, end; // position in the source
    Node() : begin(0), end(0) {}
};

struct EventType {
    std::string code, name, label;
};

std::string trim(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) ++a;
    while (b > a && isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::string lower(std::string s)
{
    for (size_t i = 0; i < s.size(); ++i)
        if ((unsigned char)s[i] < 128) s[i] = char(tolower((unsigned char)s[i]));
    return s;
}

std::string unescape(const std::string &s)
{
    static const char *from[] = { "&lt;", "&gt;", "&quot;", "&apos;", "&amp;" };
    static const char to[] = { '<', '>', '"', '\'', '&' };
    std::string out;
    for (size_t i = 0; i < s.size();) {
        bool hit = false;
        if (s[i] == '&')
            for (int k = 0; k < 5 && !hit; ++k)
                if (s.compare(i, strlen(from[k]), from[k]) == 0) {
                    out += to[k];
                    i += strlen(from[k]);
                    hit = true;
                }
        if (!hit) out += s[i++];
    }
    return out;
}

// Small XML tree reader: elements, attributes, text; skips <?..?>, <!--..--> and <!..>.
bool readTree(const std::string &x, std::vector<Node> *nodes, std::string *error)
{
    std::vector<int> stack;
    nodes->push_back(Node()); // [0] = document
    stack.push_back(0);
    size_t i = 0;
    while (i < x.size()) {
        const size_t lt = x.find('<', i);
        if (lt == std::string::npos) break;
        (*nodes)[stack.back()].text += x.substr(i, lt - i);
        if (x.compare(lt, 4, "<!--") == 0) {
            const size_t e = x.find("-->", lt + 4);
            if (e == std::string::npos) { *error = "comment not closed"; return false; }
            i = e + 3;
            continue;
        }
        // End of the tag, ignoring '>' inside quotes.
        size_t gt = lt + 1;
        char q = 0;
        for (; gt < x.size(); ++gt) {
            if (q) { if (x[gt] == q) q = 0; }
            else if (x[gt] == '"' || x[gt] == '\'') q = x[gt];
            else if (x[gt] == '>') break;
        }
        if (gt >= x.size()) { *error = "tag not closed"; return false; }
        i = gt + 1;
        if (x[lt + 1] == '?' || x[lt + 1] == '!') continue;
        if (x[lt + 1] == '/') {
            const std::string name = trim(x.substr(lt + 2, gt - lt - 2));
            if (stack.size() < 2 || (*nodes)[stack.back()].name != name) {
                *error = "unexpected </" + name + ">";
                return false;
            }
            (*nodes)[stack.back()].end = i;
            stack.pop_back();
            continue;
        }
        const bool empty = x[gt - 1] == '/';
        const std::string tag = x.substr(lt + 1, gt - lt - 1 - (empty ? 1 : 0));
        Node n;
        n.begin = lt;
        n.end = i;
        size_t p = 0;
        while (p < tag.size() && !isspace((unsigned char)tag[p])) ++p;
        n.name = tag.substr(0, p);
        while (p < tag.size()) {
            while (p < tag.size() && isspace((unsigned char)tag[p])) ++p;
            const size_t eq = tag.find('=', p);
            if (eq == std::string::npos) break;
            size_t v = eq + 1;
            while (v < tag.size() && isspace((unsigned char)tag[v])) ++v;
            if (v >= tag.size() || (tag[v] != '"' && tag[v] != '\'')) { *error = "bad attribute"; return false; }
            const size_t close = tag.find(tag[v], v + 1);
            if (close == std::string::npos) { *error = "bad attribute"; return false; }
            n.attrs.push_back(Attr(trim(tag.substr(p, eq - p)), unescape(tag.substr(v + 1, close - v - 1))));
            p = close + 1;
        }
        const int id = int(nodes->size());
        nodes->push_back(n);
        (*nodes)[stack.back()].kids.push_back(id);
        if (!empty) stack.push_back(id);
        if (nodes->size() > 20000 || stack.size() > 50) { *error = "too large"; return false; }
    }
    if (stack.size() != 1) { *error = "file is cut off"; return false; }
    return true;
}

std::string attr(const Node &n, const char *name)
{
    for (size_t i = 0; i < n.attrs.size(); ++i)
        if (n.attrs[i].first == name) return n.attrs[i].second;
    return std::string();
}

// "1".."3" or a colour word. 0 = explicitly none, -1 = not a level.
int levelOf(const std::string &value)
{
    const std::string v = lower(trim(value));
    if (v.size() == 1 && v[0] >= '0' && v[0] <= '3') return v[0] - '0';
    if (v == "yellow" || v == "citrom" || v == "citromsárga" || v == "sárga") return 1;
    if (v == "orange" || v == "narancs" || v == "narancssárga") return 2;
    if (v == "red" || v == "piros" || v == "vörös") return 3;
    if (v == "green" || v == "zöld") return 0;
    return -1;
}

const EventType *eventOf(const std::vector<EventType> &types, const std::string &value)
{
    const std::string v = trim(value);
    for (size_t i = 0; i < types.size(); ++i)
        if (!v.empty() && (v == types[i].code || v == types[i].name || v == types[i].label)) return &types[i];
    return 0;
}

bool isLevelKey(const std::string &key)
{
    const std::string k = lower(key);
    return k.find("level") != std::string::npos || k.find("szint") != std::string::npos
        || k.find("color") != std::string::npos || k.find("colour") != std::string::npos
        || k.find("fokozat") != std::string::npos || k.find("severity") != std::string::npos;
}

struct Clues {
    const EventType *event;
    int level; // -1 = none found
    Clues() : event(0), level(-1) {}
};

void addClue(const std::vector<EventType> &types, const std::string &key, const std::string &value, Clues *c)
{
    const EventType *byKey = eventOf(types, key), *byValue = eventOf(types, value);
    const int l = levelOf(value);
    if (byKey && !c->event) c->event = byKey;                   // wind="2" or <wind>2</wind>
    else if (byValue && !c->event && !isLevelKey(key)) c->event = byValue; // code="b" or type="wind"
    // A bare number under any other name (an id, a count) is not taken as a level; a colour word is.
    const bool word = trim(value).size() > 1;
    if (l >= 0 && (isLevelKey(key) || byKey || (word && c->level < 0))) c->level = l;
}

void addItem(const Clues &c, AlertArea *area)
{
    if (c.level == 0) return; // written out, but explicitly "none"
    AlertItem item;
    item.level = c.level > 0 ? c.level : 0;
    if (c.event) item.event = c.event->label;
    area->items.push_back(item);
}

// One element inside an area. A wrapper that only holds other elements is looked through.
void readItem(const std::vector<Node> &nodes, int id, const std::vector<EventType> &types, AlertArea *area)
{
    const Node &n = nodes[id];
    if (n.attrs.empty() && trim(n.text).empty() && !n.kids.empty()) {
        bool nested = false;
        for (size_t i = 0; i < n.kids.size(); ++i) {
            const Node &k = nodes[n.kids[i]];
            if (!k.attrs.empty() || !k.kids.empty() || eventOf(types, k.name)) nested = true;
        }
        if (nested) {
            for (size_t i = 0; i < n.kids.size(); ++i) readItem(nodes, n.kids[i], types, area);
            return;
        }
    }
    Clues c;
    for (size_t i = 0; i < n.attrs.size(); ++i) addClue(types, n.attrs[i].first, n.attrs[i].second, &c);
    addClue(types, n.name, n.text, &c);
    for (size_t i = 0; i < n.kids.size(); ++i) {
        const Node &k = nodes[n.kids[i]];
        for (size_t j = 0; j < k.attrs.size(); ++j) addClue(types, k.attrs[j].first, k.attrs[j].second, &c);
        addClue(types, k.name, k.text, &c);
    }
    addItem(c, area);
}

void readArea(const std::vector<Node> &nodes, const Node &n, const std::vector<EventType> &types, AlertArea *area)
{
    Clues own;
    bool ownExtra = false;
    for (size_t i = 0; i < n.attrs.size(); ++i) {
        const std::string &key = n.attrs[i].first;
        if (key == "code" || key == "name") continue;
        if (eventOf(types, key)) { // <msgArea code="101" wind="2" ts="1">
            Clues c;
            addClue(types, key, n.attrs[i].second, &c);
            addItem(c, area);
            continue;
        }
        ownExtra = true;
        addClue(types, key, n.attrs[i].second, &own);
    }
    const size_t before = area->items.size();
    for (size_t i = 0; i < n.kids.size(); ++i) readItem(nodes, n.kids[i], types, area);
    if (!ownExtra) return;
    if (area->items.size() == before) addItem(own, area);
    else if (own.level > 0) // level on the area, events inside it
        for (size_t i = before; i < area->items.size(); ++i)
            if (area->items[i].level == 0) area->items[i].level = own.level;
}

// <area> after <msgAreas>: one or more <areadesc code="12">, one or more <info>.
// False if it is not written that way or names an area that the file does not list.
bool readWarning(const std::vector<Node> &nodes, const Node &n, const std::vector<EventType> &types, AlertDoc *doc)
{
    std::vector<size_t> where;
    std::vector<AlertItem> items;
    for (size_t i = 0; i < n.kids.size(); ++i) {
        const Node &k = nodes[n.kids[i]];
        if (k.name == "areadesc") {
            size_t a = 0;
            while (a < doc->areas.size() && doc->areas[a].code != attr(k, "code")) ++a;
            if (a == doc->areas.size()) return false;
            where.push_back(a);
        } else if (k.name == "info") {
            AlertItem item;
            for (size_t j = 0; j < k.kids.size(); ++j) {
                const Node &f = nodes[k.kids[j]];
                const std::string text = trim(unescape(f.text));
                if (f.name == "event") {
                    const EventType *known = eventOf(types, attr(f, "code"));
                    item.event = !text.empty() ? text : (known ? known->label : std::string());
                } else if (f.name == "level") {
                    int l = levelOf(text);
                    if (l < 0) l = levelOf(attr(f, "code"));
                    item.level = l > 0 ? l : 0; // a warning without a readable level is still a warning
                } else if ((f.name == "description" || f.name == "remark") && !text.empty()) {
                    item.description += (item.description.empty() ? "" : "\n") + text;
                }
            }
            items.push_back(item);
        } else {
            return false;
        }
    }
    if (where.empty() || items.empty()) return false;
    for (size_t i = 0; i < where.size(); ++i) {
        std::vector<AlertItem> &to = doc->areas[where[i]].items;
        to.insert(to.end(), items.begin(), items.end());
    }
    return true;
}

bool isKnownSection(const std::string &name)
{
    static const char *known[] = { "issued", "expires", "sender", "status", "msgType", "lang", "identifier",
                                   "note", "leveloverone", "msgImages", "eventtypes", "msgAreas" };
    for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); ++i)
        if (name == known[i]) return true;
    return false;
}

unsigned le(const std::string &s, size_t at, int bytes)
{
    unsigned v = 0;
    for (int i = bytes - 1; i >= 0; --i) v = (v << 8) | (unsigned char)s[at + i];
    return v;
}

} // namespace

const AlertArea *AlertDoc::area(const std::string &code) const
{
    for (size_t i = 0; i < areas.size(); ++i)
        if (areas[i].code == code) return &areas[i];
    return 0;
}

AlertDoc parseAlertXml(const std::string &xml)
{
    AlertDoc doc;
    std::vector<Node> nodes;
    if (!readTree(xml, &nodes, &doc.error)) return doc;
    int root = -1;
    for (size_t i = 0; i < nodes[0].kids.size(); ++i)
        if (nodes[nodes[0].kids[i]].name == "msg") root = nodes[0].kids[i];
    if (root < 0) { doc.error = "no <msg>"; return doc; }

    std::vector<EventType> types;
    std::string status, over;
    int areasNode = -1;
    std::vector<int> warnings;
    int oddNode = -1; // first part that the quiet files do not have
    const std::vector<int> &top = nodes[root].kids;
    for (size_t i = 0; i < top.size(); ++i) {
        const Node &n = nodes[top[i]];
        const std::string text = trim(unescape(n.text));
        if (n.name == "issued") { doc.issued = text; doc.issuedCode = attr(n, "code"); }
        else if (n.name == "expires") doc.expires = text;
        else if (n.name == "note") doc.note = text;
        else if (n.name == "status") status = text;
        else if (n.name == "leveloverone") over = lower(text);
        else if (n.name == "msgAreas") areasNode = top[i];
        else if (n.name == "area") warnings.push_back(top[i]);
        else if (n.name == "eventtypes") {
            for (size_t j = 0; j < n.kids.size(); ++j) {
                const Node &k = nodes[n.kids[j]];
                EventType t;
                t.code = attr(k, "code");
                t.name = attr(k, "name");
                t.label = trim(unescape(k.text));
                types.push_back(t);
                if (oddNode < 0 && (!k.kids.empty() || k.attrs.size() > 2)) oddNode = n.kids[j];
            }
        } else if (oddNode < 0 && !isKnownSection(n.name)) oddNode = top[i];
    }
    if (status != "actual") { doc.error = "status is \"" + status + "\""; return doc; }
    if (areasNode < 0) { doc.error = "no <msgAreas>"; return doc; }

    const Node &an = nodes[areasNode];
    for (size_t i = 0; i < an.kids.size(); ++i) {
        const Node &n = nodes[an.kids[i]];
        if (n.name != "msgArea" || attr(n, "code").empty()) {
            if (oddNode < 0) oddNode = an.kids[i];
            continue;
        }
        AlertArea area;
        area.code = attr(n, "code");
        area.name = trim(unescape(n.text));
        if (area.name.empty()) area.name = attr(n, "name");
        readArea(nodes, n, types, &area);
        if (!area.items.empty() && doc.sample.empty()) doc.sample = xml.substr(n.begin, n.end - n.begin);
        doc.areas.push_back(area);
    }
    if (doc.areas.empty()) { doc.error = "no areas"; return doc; }
    for (size_t i = 0; i < warnings.size(); ++i) {
        const Node &n = nodes[warnings[i]];
        if (!readWarning(nodes, n, types, &doc)) {
            if (oddNode < 0) oddNode = warnings[i];
        } else if (doc.sample.empty()) {
            doc.sample = xml.substr(n.begin, n.end - n.begin);
        }
    }
    size_t flagged = 0;
    for (size_t i = 0; i < doc.areas.size(); ++i) flagged += doc.areas[i].items.empty() ? 0 : 1;
    doc.unreadable = oddNode >= 0 || (over != "no" && flagged == 0);
    if (doc.unreadable && doc.sample.empty())
        doc.sample = oddNode >= 0 ? xml.substr(nodes[oddNode].begin, nodes[oddNode].end - nodes[oddNode].begin)
                                  : "leveloverone=" + over;
    if (doc.sample.size() > 600) doc.sample.resize(600);
    doc.ok = true;
    return doc;
}

std::string newestFile(const std::string &listing, const std::string &prefix, const std::string &suffix)
{
    std::string best;
    const size_t len = prefix.size() + 13 + suffix.size(); // yyyymmdd_hhmm
    for (size_t p = listing.find(prefix); p != std::string::npos; p = listing.find(prefix, p + 1)) {
        const std::string name = listing.substr(p, len);
        if (name.size() != len || name.compare(len - suffix.size(), suffix.size(), suffix) != 0) continue;
        bool good = true;
        for (int i = 0; i < 13 && good; ++i) {
            const char c = name[prefix.size() + i];
            good = i == 8 ? c == '_' : (c >= '0' && c <= '9');
        }
        if (good && name > best) best = name;
    }
    return best;
}

bool unzipFirst(const std::string &zip, std::string *out)
{
    const size_t kMax = 2 * 1024 * 1024;
    out->clear();
    if (zip.size() < 30 || le(zip, 0, 4) != 0x04034b50) return false;
    const unsigned flags = le(zip, 6, 2), method = le(zip, 8, 2), crc = le(zip, 14, 4), packed = le(zip, 18, 4);
    const size_t start = 30 + le(zip, 26, 2) + le(zip, 28, 2);
    if (start >= zip.size() || (flags & 1)) return false; // bit 0 = encrypted
    if (method == 0) {
        if ((flags & 8) || packed > kMax || packed > zip.size() - start) return false;
        *out = zip.substr(start, packed);
    } else if (method == 8) {
        z_stream z;
        memset(&z, 0, sizeof(z));
        if (inflateInit2(&z, -MAX_WBITS) != Z_OK) return false;
        z.next_in = (Bytef *)(zip.data() + start);
        z.avail_in = uInt(zip.size() - start);
        std::vector<char> buf(32768);
        int rc = Z_OK;
        while (rc == Z_OK && out->size() <= kMax) {
            z.next_out = (Bytef *)&buf[0];
            z.avail_out = uInt(buf.size());
            rc = inflate(&z, Z_NO_FLUSH);
            out->append(&buf[0], buf.size() - z.avail_out);
        }
        inflateEnd(&z);
        if (rc != Z_STREAM_END) return false;
    } else {
        return false;
    }
    if (flags & 8) return true; // the CRC follows the data; inflate already saw a clean end
    return crc32(0, (const Bytef *)out->data(), uInt(out->size())) == crc;
}
