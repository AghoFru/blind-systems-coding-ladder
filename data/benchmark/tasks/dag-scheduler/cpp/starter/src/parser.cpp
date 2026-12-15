#include "parser.hpp"

#include <set>

#include "text.hpp"

namespace {

void parseWorkers(Problem& p, const std::vector<std::string>& f, int line) {
    if (f.size() != 2) {
        throw lineError(line, "workers needs one integer");
    }
    int n = 0;
    if (!parseInt(f[1], n) || n < 1 || n > kMaxWorkers) {
        throw lineError(line, "bad worker count '" + f[1] + "'");
    }
    p.workers = n;
}

void parseResource(Problem& p, const std::vector<std::string>& f, int line) {
    if (f.size() != 3) {
        throw lineError(line, "resource needs a name and a count");
    }
    if (!validName(f[1])) {
        throw lineError(line, "bad resource name '" + f[1] + "'");
    }
    int n = 0;
    if (!parseInt(f[2], n) || n < 1 || n > kMaxCount) {
        throw lineError(line, "bad resource count '" + f[2] + "'");
    }
    ResourceDecl rd;
    rd.name = f[1];
    rd.count = n;
    rd.line = line;
    p.resources.push_back(rd);
}

void parseResList(JobDecl& job, const std::string& val, int line) {
    for (const std::string& item : splitList(val)) {
        std::string name;
        std::string cnt;
        bool ok = splitPair(item, ':', name, cnt);
        if (!ok || !validName(name)) {
            throw lineError(line, "bad resource request '" + item + "'");
        }
        int n = 0;
        if (!parseInt(cnt, n) || n < 1 || n > kMaxCount) {
            throw lineError(line, "bad resource amount '" + cnt + "'");
        }
        ResourceReq rq;
        rq.name = name;
        rq.count = n;
        job.res.push_back(rq);
    }
}

void applyAttr(JobDecl& job, const std::string& key, const std::string& val, int line) {
    if (key == "dur") {
        int n = 0;
        if (!parseInt(val, n) || n < 1 || n > kMaxDuration) {
            throw lineError(line, "bad duration '" + val + "'");
        }
        job.dur = n;
    } else if (key == "prio") {
        int n = 0;
        if (!parseInt(val, n)) {
            throw lineError(line, "bad priority '" + val + "'");
        }
        job.prio = n;
    } else if (key == "after") {
        for (const std::string& name : splitList(val)) {
            if (!validName(name)) {
                throw lineError(line, "bad dependency name '" + name + "'");
            }
            job.after.push_back(name);
        }
    } else if (key == "res") {
        parseResList(job, val, line);
    } else {
        throw lineError(line, "unknown attribute '" + key + "'");
    }
}

void parseJob(Problem& p, const std::vector<std::string>& f, int line) {
    if (f.size() < 2) {
        throw lineError(line, "job needs a name");
    }
    if (!validName(f[1])) {
        throw lineError(line, "bad job name '" + f[1] + "'");
    }
    JobDecl job;
    job.name = f[1];
    job.line = line;
    std::set<std::string> seen;
    for (size_t i = 2; i < f.size(); i++) {
        std::string key;
        std::string val;
        if (!splitPair(f[i], '=', key, val)) {
            throw lineError(line, "expected key=value, got '" + f[i] + "'");
        }
        if (seen.count(key) > 0) {
            throw lineError(line, "attribute '" + key + "' given twice");
        }
        seen.insert(key);
        applyAttr(job, key, val, line);
    }
    if (seen.count("dur") == 0) {
        throw lineError(line, "job '" + job.name + "' has no dur");
    }
    p.jobs.push_back(job);
}

}  // namespace

Problem parse(const std::string& text) {
    Problem p;
    bool seenWorkers = false;
    bool seenRun = false;
    std::vector<std::string> lines = splitLines(text);
    for (size_t i = 0; i < lines.size(); i++) {
        int lineNo = static_cast<int>(i) + 1;
        std::vector<std::string> fields = splitFields(stripComment(lines[i]));
        if (fields.empty()) {
            continue;
        }
        const std::string& head = fields[0];
        if (head == "workers") {
            if (seenWorkers) {
                throw lineError(lineNo, "workers declared twice");
            }
            seenWorkers = true;
            parseWorkers(p, fields, lineNo);
        } else if (head == "resource") {
            parseResource(p, fields, lineNo);
        } else if (head == "job") {
            parseJob(p, fields, lineNo);
        } else if (head == "run") {
            if (fields.size() != 1) {
                throw lineError(lineNo, "run takes no arguments");
            }
            seenRun = true;
        } else {
            throw lineError(lineNo, "unknown directive '" + head + "'");
        }
        if (seenRun) {
            break;
        }
    }
    if (!seenWorkers) {
        throw InputError("missing workers");
    }
    if (!seenRun) {
        throw InputError("missing run");
    }
    return p;
}
