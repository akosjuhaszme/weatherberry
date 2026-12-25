// SPDX-License-Identifier: MIT
// Reads HungaroMet's open warning files (odp.met.hu/weather/warnings). Plain C++, no Qt,
// no exceptions, so tests/ can run it on a PC.
//
// The published description does not document how an ACTIVE warning is written. The first real
// one (2026-12-25, tests/data/wchx_fog.xml) lists all areas in <msgAreas> as in a quiet file and
// adds <area><areadesc code="12">..</areadesc><info>event, level, description</info></area> after it.
// Only a file that looks exactly like the quiet ones counts as clear. A layout not seen before
// is reported, at worst as "a warning this app cannot read".
#ifndef ALERTPARSER_H
#define ALERTPARSER_H

#include <string>
#include <vector>

struct AlertItem {
    int level;          // 1 yellow, 2 orange, 3 red, 0 = there is something, but the level is unknown
    std::string event;  // HungaroMet's own name for it, e.g. "Széllökés"; empty = unknown
    std::string description; // HungaroMet's own text and remark, in Hungarian; may be empty
    AlertItem() : level(0) {}
};

struct AlertArea {
    std::string code;   // district ("101") or county ("13")
    std::string name;   // as published, e.g. "Szegedi" or "Pest"
    std::vector<AlertItem> items; // empty = no warning
};

struct AlertDoc {
    bool ok;
    std::string error;
    std::string issued;     // as published
    std::string issuedCode; // "yyyy-MM-dd hh:mm:ss" UTC
    std::string expires;    // as published: "yyyyMMdd" or free text
    std::string note;       // the file's own title
    bool unreadable;        // warnings seem to exist, but not where this reader looks
    std::string sample;     // raw text of the first non-quiet part, for the log
    std::vector<AlertArea> areas;
    AlertDoc() : ok(false), unreadable(false) {}
    const AlertArea *area(const std::string &code) const;
};

AlertDoc parseAlertXml(const std::string &xml);

// Newest "<prefix>yyyymmdd_hhmm<suffix>" in an Apache directory listing, or "".
std::string newestFile(const std::string &listing, const std::string &prefix, const std::string &suffix);

// Unpacks the first file of a small .zip. False on any damage or if it is over 2 MB.
bool unzipFirst(const std::string &zip, std::string *out);

#endif
