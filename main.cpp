// DataVault - Week 2: Filtering, Updating and Deleting (+ persistence)
//
// Builds on Week 1. A "table" is a vector of records; a record is a map of
// field name -> value. New this week:
//   SELECT WHERE / UPDATE WHERE ... SET / DELETE WHERE   (with optional AND)
//   Load-on-start and save-on-quit to a text file (see README for the format)

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using Record = std::map<std::string, std::string>;
using Table = std::vector<Record>;

// ---------- small string helpers ----------

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return s.substr(start, end - start);
}

std::string toUpper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

// Splits a line on whitespace. Double quotes group text containing spaces,
// e.g.  name="Asha Rao"  becomes the single token  name=Asha Rao
// Returns false if a quote is left open.
bool tokenize(const std::string& line, std::vector<std::string>& tokens) {
    tokens.clear();
    std::string current;
    bool inQuotes = false;
    bool hasToken = false;  // lets an empty "" still count as a token

    for (char c : line) {
        if (c == '"') {
            inQuotes = !inQuotes;
            hasToken = true;
        } else if (std::isspace(static_cast<unsigned char>(c)) && !inQuotes) {
            if (hasToken) {
                tokens.push_back(current);
                current.clear();
                hasToken = false;
            }
        } else {
            current += c;
            hasToken = true;
        }
    }
    if (inQuotes) return false;
    if (hasToken) tokens.push_back(current);
    return true;
}

// ---------- database state ----------

struct Database {
    Table table;
    std::vector<std::string> columns;  // column order = order fields first appeared

    void addColumnIfNew(const std::string& name) {
        if (std::find(columns.begin(), columns.end(), name) == columns.end())
            columns.push_back(name);
    }

    // After deletes, drop columns that no remaining record uses.
    void rebuildColumns() {
        std::vector<std::string> kept;
        for (const auto& col : columns) {
            bool used = std::any_of(table.begin(), table.end(),
                                    [&](const Record& r) { return r.count(col) > 0; });
            if (used) kept.push_back(col);
        }
        columns = kept;
    }
};

struct Condition {
    std::string field;
    std::string value;
};

// ---------- parsing helpers (parsing is kept separate from execution) ----------

// Parses one "key=value" token. On failure fills `err` and returns false.
bool parseKeyValue(const std::string& tok, std::string& key, std::string& value, std::string& err) {
    size_t eq = tok.find('=');
    if (eq == std::string::npos) {
        err = "'" + tok + "' is missing '='. Fields must look like key=value.";
        return false;
    }
    key = trim(tok.substr(0, eq));
    value = trim(tok.substr(eq + 1));
    if (key.empty()) {
        err = "'" + tok + "' has an empty field name before '='.";
        return false;
    }
    if (value.empty()) {
        err = "field '" + key + "' has no value after '='.";
        return false;
    }
    return true;
}

// Parses a list of key=value tokens (tokens[from..]) into a Record.
bool parseFields(const std::vector<std::string>& tokens, size_t from, Record& out, std::string& err) {
    out.clear();
    for (size_t i = from; i < tokens.size(); ++i) {
        std::string k, v;
        if (!parseKeyValue(tokens[i], k, v, err)) return false;
        if (out.count(k)) {
            err = "field '" + k + "' appears more than once.";
            return false;
        }
        out[k] = v;
    }
    return true;
}

// Parses "field=value [AND field=value ...]" starting at tokens[idx].
// Stops at the end of the line or at a SET keyword; idx is left pointing there.
bool parseConditions(const std::vector<std::string>& tokens, size_t& idx,
                     std::vector<Condition>& conds, std::string& err) {
    conds.clear();
    while (true) {
        if (idx >= tokens.size() || toUpper(tokens[idx]) == "SET" || toUpper(tokens[idx]) == "AND") {
            err = "expected a condition like field=value here.";
            return false;
        }
        Condition c;
        if (!parseKeyValue(tokens[idx], c.field, c.value, err)) return false;
        conds.push_back(c);
        ++idx;

        if (idx >= tokens.size() || toUpper(tokens[idx]) == "SET") return true;
        if (toUpper(tokens[idx]) == "AND") {
            ++idx;  // loop again: an AND must be followed by another condition
            continue;
        }
        err = "unexpected '" + tokens[idx] + "'. Join conditions with AND.";
        return false;
    }
}

bool matches(const Record& rec, const std::vector<Condition>& conds) {
    for (const auto& c : conds) {
        auto it = rec.find(c.field);
        if (it == rec.end() || it->second != c.value) return false;
    }
    return true;
}

// ---------- output ----------

void printTable(const std::vector<std::string>& columns, const Table& rows) {
    // Column width = longest of header and every value in that column.
    std::vector<size_t> widths;
    for (const auto& col : columns) {
        size_t w = col.size();
        for (const auto& rec : rows) {
            auto it = rec.find(col);
            w = std::max(w, it == rec.end() ? size_t(1) : it->second.size());
        }
        widths.push_back(w);
    }

    auto printSeparator = [&]() {
        std::cout << '+';
        for (size_t w : widths) std::cout << std::string(w + 2, '-') << '+';
        std::cout << '\n';
    };
    auto printRow = [&](const std::vector<std::string>& cells) {
        std::cout << '|';
        for (size_t i = 0; i < cells.size(); ++i)
            std::cout << ' ' << cells[i] << std::string(widths[i] - cells[i].size(), ' ') << " |";
        std::cout << '\n';
    };

    printSeparator();
    printRow(columns);
    printSeparator();
    for (const auto& rec : rows) {
        std::vector<std::string> cells;
        for (const auto& col : columns) {
            auto it = rec.find(col);
            cells.push_back(it == rec.end() ? "-" : it->second);  // "-" = field not set
        }
        printRow(cells);
    }
    printSeparator();
    std::cout << rows.size() << " record(s)\n";
}

void printHelp() {
    std::cout <<
        "Supported commands (case-insensitive):\n"
        "  INSERT key=value [key=value ...]     Add a record, e.g. INSERT name=Asha age=21\n"
        "                                       Use quotes for spaces: name=\"Asha Rao\"\n"
        "  SELECT ALL                           Show every record as a table\n"
        "  SELECT WHERE f=v [AND f=v ...]       Show only records matching every condition\n"
        "  UPDATE WHERE f=v [AND ...] SET f=v [f=v ...]\n"
        "                                       Change fields on all matching records\n"
        "  DELETE WHERE f=v [AND f=v ...]       Remove all matching records\n"
        "  HELP                                 Show this message\n"
        "  QUIT                                 Save to disk and exit\n";
}

// ---------- commands ----------

void doInsert(Database& db, const std::vector<std::string>& tokens) {
    if (tokens.size() < 2) {
        std::cout << "Error: INSERT needs at least one key=value pair. Example: INSERT name=Asha age=21\n";
        return;
    }
    Record rec;
    std::string err;
    if (!parseFields(tokens, 1, rec, err)) {
        std::cout << "Error: " << err << "\n";
        return;
    }
    // Columns keep the order in which the user typed the fields.
    for (size_t i = 1; i < tokens.size(); ++i)
        db.addColumnIfNew(trim(tokens[i].substr(0, tokens[i].find('='))));
    db.table.push_back(rec);
    std::cout << "OK: inserted 1 record (" << db.table.size() << " total).\n";
}

void doSelectAll(const Database& db) {
    if (db.table.empty()) {
        std::cout << "(table is empty)\n";
        return;
    }
    printTable(db.columns, db.table);
}

void doSelectWhere(const Database& db, const std::vector<std::string>& tokens) {
    size_t idx = 2;
    std::vector<Condition> conds;
    std::string err;
    if (!parseConditions(tokens, idx, conds, err) || idx != tokens.size()) {
        std::cout << "Error: " << (err.empty() ? "SELECT WHERE cannot have a SET clause." : err)
                  << "\nUsage: SELECT WHERE field=value [AND field=value ...]\n";
        return;
    }
    Table result;
    for (const auto& rec : db.table)
        if (matches(rec, conds)) result.push_back(rec);

    if (result.empty()) {
        std::cout << "(no matching records)\n";
        return;
    }
    printTable(db.columns, result);
}

void doUpdate(Database& db, const std::vector<std::string>& tokens) {
    const char* usage = "\nUsage: UPDATE WHERE field=value [AND ...] SET field=value [field=value ...]\n";
    size_t idx = 2;
    std::vector<Condition> conds;
    std::string err;
    if (!parseConditions(tokens, idx, conds, err)) {
        std::cout << "Error: " << err << usage;
        return;
    }
    if (idx >= tokens.size()) {  // ran out of tokens before SET
        std::cout << "Error: UPDATE needs a SET clause." << usage;
        return;
    }
    ++idx;  // skip SET
    if (idx >= tokens.size()) {
        std::cout << "Error: SET needs at least one field=value." << usage;
        return;
    }
    Record changes;
    if (!parseFields(tokens, idx, changes, err)) {
        std::cout << "Error: " << err << usage;
        return;
    }

    size_t count = 0;
    for (auto& rec : db.table) {
        if (!matches(rec, conds)) continue;
        for (const auto& kv : changes) rec[kv.first] = kv.second;  // modify in place
        ++count;
    }
    if (count > 0)
        for (size_t i = idx; i < tokens.size(); ++i)
            db.addColumnIfNew(trim(tokens[i].substr(0, tokens[i].find('='))));
    std::cout << "OK: updated " << count << " record(s).\n";
}

void doDelete(Database& db, const std::vector<std::string>& tokens) {
    size_t idx = 2;
    std::vector<Condition> conds;
    std::string err;
    if (!parseConditions(tokens, idx, conds, err) || idx != tokens.size()) {
        std::cout << "Error: " << (err.empty() ? "DELETE cannot have a SET clause." : err)
                  << "\nUsage: DELETE WHERE field=value [AND field=value ...]\n";
        return;
    }
    // Build a new vector of the records we KEEP: simpler than erasing while iterating.
    Table kept;
    for (const auto& rec : db.table)
        if (!matches(rec, conds)) kept.push_back(rec);
    size_t removed = db.table.size() - kept.size();
    db.table = kept;
    db.rebuildColumns();
    std::cout << "OK: deleted " << removed << " record(s) (" << db.table.size() << " remaining).\n";
}

// ---------- persistence (file format documented in README) ----------

std::string escapeText(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == ';') out += "\\;";
        else if (c == '=') out += "\\=";
        else if (c == '\n') out += "\\n";
        else out += c;
    }
    return out;
}

std::string unescapeText(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            ++i;
            out += (s[i] == 'n') ? '\n' : s[i];
        } else {
            out += s[i];
        }
    }
    return out;
}

// Splits on `delim`, ignoring delimiters that are escaped with a backslash.
// The pieces are returned still escaped.
std::vector<std::string> splitUnescaped(const std::string& s, char delim) {
    std::vector<std::string> parts;
    std::string cur;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            cur += s[i];
            cur += s[++i];
        } else if (s[i] == delim) {
            parts.push_back(cur);
            cur.clear();
        } else {
            cur += s[i];
        }
    }
    parts.push_back(cur);
    return parts;
}

bool saveTable(const Database& db, const std::string& path) {
    std::ofstream out(path);
    if (!out) return false;
    out << "#DATAVAULT 1\n";
    out << "#COLUMNS ";
    for (size_t i = 0; i < db.columns.size(); ++i)
        out << (i ? ";" : "") << escapeText(db.columns[i]);
    out << "\n";
    for (const auto& rec : db.table) {
        bool first = true;
        // write in column order so files are stable and readable
        for (const auto& col : db.columns) {
            auto it = rec.find(col);
            if (it == rec.end()) continue;
            out << (first ? "" : ";") << escapeText(col) << "=" << escapeText(it->second);
            first = false;
        }
        out << "\n";
    }
    return static_cast<bool>(out);
}

// Returns false only if the file exists but cannot be read at all.
// A missing file is not an error: we simply start with an empty table.
bool loadTable(Database& db, const std::string& path) {
    std::ifstream in(path);
    if (!in) return true;  // no save file yet

    db.table.clear();
    db.columns.clear();

    std::string line;
    size_t lineNo = 0, skipped = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();  // Windows line endings
        if (line.empty()) continue;

        if (line[0] == '#') {
            const std::string prefix = "#COLUMNS ";
            if (line.compare(0, prefix.size(), prefix) == 0) {
                for (const auto& c : splitUnescaped(line.substr(prefix.size()), ';'))
                    if (!c.empty()) db.addColumnIfNew(unescapeText(c));
            }
            continue;  // header or comment
        }

        Record rec;
        bool ok = true;
        for (const auto& pair : splitUnescaped(line, ';')) {
            // find the first unescaped '='
            size_t eq = std::string::npos;
            for (size_t i = 0; i < pair.size(); ++i) {
                if (pair[i] == '\\') { ++i; continue; }
                if (pair[i] == '=') { eq = i; break; }
            }
            if (eq == std::string::npos || eq == 0) { ok = false; break; }
            rec[unescapeText(pair.substr(0, eq))] = unescapeText(pair.substr(eq + 1));
        }
        if (!ok || rec.empty()) {
            std::cout << "Warning: skipped malformed line " << lineNo << " in " << path << "\n";
            ++skipped;
            continue;
        }
        for (const auto& kv : rec) db.addColumnIfNew(kv.first);
        db.table.push_back(rec);
    }
    std::cout << "Loaded " << db.table.size() << " record(s) from " << path;
    if (skipped) std::cout << " (" << skipped << " line(s) skipped)";
    std::cout << "\n";
    return true;
}

void saveAndReport(const Database& db, const std::string& path) {
    if (saveTable(db, path))
        std::cout << "Saved " << db.table.size() << " record(s) to " << path << "\n";
    else
        std::cout << "Error: could not write " << path << " - your data was NOT saved.\n";
}

// ---------- main loop ----------

int main(int argc, char* argv[]) {
    const std::string savePath = (argc > 1) ? argv[1] : "datavault.db";

    Database db;
    std::cout << "DataVault v0.2 - type HELP for commands, QUIT to save and exit.\n";
    loadTable(db, savePath);

    std::string line;
    while (true) {
        std::cout << "datavault> " << std::flush;
        if (!std::getline(std::cin, line)) {  // Ctrl+D / end of input
            std::cout << "\n";
            saveAndReport(db, savePath);
            std::cout << "Bye!\n";
            break;
        }
        line = trim(line);
        if (line.empty()) continue;

        std::vector<std::string> tokens;
        if (!tokenize(line, tokens)) {
            std::cout << "Error: unmatched double quote (\") in command.\n";
            continue;
        }

        const std::string cmd = toUpper(tokens[0]);
        const std::string sub = tokens.size() > 1 ? toUpper(tokens[1]) : "";

        if (cmd == "INSERT") {
            doInsert(db, tokens);
        } else if (cmd == "SELECT") {
            if (sub == "ALL" && tokens.size() == 2)
                doSelectAll(db);
            else if (sub == "WHERE")
                doSelectWhere(db, tokens);
            else
                std::cout << "Error: unknown SELECT form. Use SELECT ALL or SELECT WHERE field=value\n";
        } else if (cmd == "UPDATE") {
            if (sub == "WHERE") doUpdate(db, tokens);
            else std::cout << "Error: UPDATE must start with WHERE. Usage: UPDATE WHERE field=value SET field=value\n";
        } else if (cmd == "DELETE") {
            if (sub == "WHERE") doDelete(db, tokens);
            else std::cout << "Error: DELETE must start with WHERE. Usage: DELETE WHERE field=value\n";
        } else if (cmd == "HELP") {
            printHelp();
        } else if (cmd == "QUIT" || cmd == "EXIT") {
            saveAndReport(db, savePath);
            std::cout << "Bye!\n";
            break;
        } else {
            std::cout << "Error: unknown command '" << tokens[0] << "'. Type HELP to see what is supported.\n";
        }
    }
    return 0;
}
