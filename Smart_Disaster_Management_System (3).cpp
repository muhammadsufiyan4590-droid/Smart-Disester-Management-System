// Smart Disaster Management System
// Console program with file handling. Written in plain C++98 so it compiles in
// Dev-C++ 5.11 (TDM-GCC 4.9.2) without changing any compiler setting.
//
// Modules: Disaster Reporting, Victim Registration, Emergency Contacts,
//          Resource Management, Rescue Request Management, a text report and
//          a website (option 7) where records can be added, edited and deleted,
//          and option 8 to share that website with other people (admin password).
// Every module supports: Add, View all, Search, Edit, Delete.
// Data is saved in text files (disasters.txt, victims.txt, ...) in the folder
// where the program runs. Fields inside a file are separated by the | symbol.

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <ctime>
#include <cstdlib>
#include <cctype>
#include <cstdio>
#include <cstring>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#else
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif
using namespace std;

/* ======================= data description ======================= */

enum { K_TEXT = 0, K_PHONE = 1, K_NUMBER = 2, K_CHOICE = 3 };

struct Field {
    string label;
    int kind;        // K_TEXT, K_PHONE, K_NUMBER or K_CHOICE
    int choiceSet;   // index into CHOICES (only used when kind == K_CHOICE)
    bool required;
};

// One module = one menu entry. A record (row) is stored as:
// [0] = ID, [1..n] = the fields, [n+1] = registration date
struct Module {
    string title;
    string singular;
    string file;
    vector<Field> fields;
    vector< vector<string> > rows;
};

enum { M_DISASTER = 0, M_VICTIM, M_CONTACT, M_RESOURCE, M_RESCUE, M_COUNT };
enum { C_TYPES = 0, C_LEVELS, C_STATUS, C_CATS, C_RES };

vector< vector<string> > CHOICES;
Module mods[M_COUNT];

string g_password;          // admin password (only used when the website is shared online)
bool g_online = false;      // true when the website is shared with other people
bool g_listenAll = false;   // true when the server must accept connections from other computers

/* ======================= small helpers ======================= */

string trim(const string &s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

string toStr(int n) {
    ostringstream o;
    o << n;
    return o.str();
}

string lower(string s) {
    for (size_t i = 0; i < s.size(); i++) s[i] = (char)tolower((unsigned char)s[i]);
    return s;
}

// the | symbol is the file separator and one record is one line, so these are replaced inside user text
string noBar(string s) {
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '|') s[i] = '/';
        else if (s[i] == '\n' || s[i] == '\r' || s[i] == '\t') s[i] = ' ';
    }
    return s;
}

string today() {
    time_t t = time(0);
    char buf[32];
    strftime(buf, sizeof(buf), "%d %b %Y", localtime(&t));
    return string(buf);
}

string readLine() {
    string s;
    if (!getline(cin, s)) {
        cout << "\nInput closed. Goodbye.\n";
        exit(0);
    }
    return trim(s);
}

void pauseScreen() {
    cout << "\nPress Enter to continue...";
    readLine();
}

bool validNumber(const string &s) {
    if (s.empty() || s.size() > 9) return false;
    for (size_t i = 0; i < s.size(); i++)
        if (!isdigit((unsigned char)s[i])) return false;
    return true;
}

bool validPhone(const string &s) {
    if (s.size() < 3 || s.size() > 20) return false;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (!(isdigit((unsigned char)c) || c == '+' || c == '-' || c == '(' || c == ')' || c == ' '))
            return false;
    }
    return true;
}

// keeps asking until the user types a whole number between lo and hi
int readMenu(int lo, int hi) {
    while (true) {
        cout << "Enter choice: ";
        string s = readLine();
        if (validNumber(s)) {
            int n = atoi(s.c_str());
            if (n >= lo && n <= hi) return n;
        }
        cout << "Please enter a number from " << lo << " to " << hi << ".\n";
    }
}

vector<string> split(const string &line) {
    vector<string> out;
    string cur;
    for (size_t i = 0; i < line.size(); i++) {
        if (line[i] == '|') {
            out.push_back(cur);
            cur = "";
        } else {
            cur += line[i];
        }
    }
    out.push_back(cur);
    return out;
}

/* ======================= file handling ======================= */

// returns true if the file existed
bool loadModule(Module &m) {
    ifstream in(m.file.c_str());
    if (!in) return false;
    string line;
    while (getline(in, line)) {
        line = trim(line);
        if (line.empty()) continue;
        vector<string> r = split(line);
        if (r.size() == m.fields.size() + 2) m.rows.push_back(r);   // skip damaged lines
    }
    return true;
}

void saveModule(const Module &m) {
    ofstream out(m.file.c_str());
    if (!out) {
        cout << "Warning: could not write " << m.file << "\n";
        return;
    }
    for (size_t i = 0; i < m.rows.size(); i++) {
        for (size_t j = 0; j < m.rows[i].size(); j++) {
            if (j > 0) out << "|";
            out << m.rows[i][j];
        }
        out << "\n";
    }
}

/* ======================= setup ======================= */

void addChoiceSet(const char *items[], int n) {
    vector<string> v;
    for (int i = 0; i < n; i++) v.push_back(items[i]);
    CHOICES.push_back(v);
}

void addField(Module &m, const string &label, int kind, int set, bool required) {
    Field f;
    f.label = label;
    f.kind = kind;
    f.choiceSet = set;
    f.required = required;
    m.fields.push_back(f);
}

void initModules() {
    const char *types[]  = { "Flood", "Earthquake", "Fire", "Storm", "Landslide", "Other" };
    const char *levels[] = { "Low", "Medium", "High", "Critical" };
    const char *status[] = { "Pending", "In Progress", "Completed" };
    const char *cats[]   = { "Rescue", "Hospital", "Police", "Fire", "Government", "Other" };
    const char *res[]    = { "Food", "Drinking water", "Medicines", "Clothes", "Emergency supplies" };
    addChoiceSet(types, 6);
    addChoiceSet(levels, 4);
    addChoiceSet(status, 3);
    addChoiceSet(cats, 6);
    addChoiceSet(res, 5);

    Module &d = mods[M_DISASTER];
    d.title = "Disaster Reporting";  d.singular = "disaster report";  d.file = "disasters.txt";
    addField(d, "Disaster name", K_TEXT, 0, true);
    addField(d, "Location", K_TEXT, 0, true);
    addField(d, "Disaster type", K_CHOICE, C_TYPES, true);
    addField(d, "Severity", K_CHOICE, C_LEVELS, true);
    addField(d, "Basic details", K_TEXT, 0, false);

    Module &v = mods[M_VICTIM];
    v.title = "Victim Registration";  v.singular = "victim";  v.file = "victims.txt";
    addField(v, "Full name", K_TEXT, 0, true);
    addField(v, "Current location", K_TEXT, 0, true);
    addField(v, "Contact number", K_PHONE, 0, true);
    addField(v, "Needs and condition", K_TEXT, 0, false);

    Module &c = mods[M_CONTACT];
    c.title = "Emergency Contacts";  c.singular = "contact";  c.file = "contacts.txt";
    addField(c, "Organisation or person", K_TEXT, 0, true);
    addField(c, "Category", K_CHOICE, C_CATS, true);
    addField(c, "Phone number", K_PHONE, 0, true);
    addField(c, "Notes", K_TEXT, 0, false);

    Module &r = mods[M_RESOURCE];
    r.title = "Resource Management";  r.singular = "resource";  r.file = "resources.txt";
    addField(r, "Item", K_TEXT, 0, true);
    addField(r, "Category", K_CHOICE, C_RES, true);
    addField(r, "Quantity available", K_NUMBER, 0, true);
    addField(r, "Unit (litres, packs...)", K_TEXT, 0, true);
    addField(r, "Stored at", K_TEXT, 0, false);

    Module &q = mods[M_RESCUE];
    q.title = "Rescue Request Management";  q.singular = "rescue request";  q.file = "rescues.txt";
    addField(q, "Requester name", K_TEXT, 0, true);
    addField(q, "Location", K_TEXT, 0, true);
    addField(q, "Contact number", K_PHONE, 0, true);
    addField(q, "Status", K_CHOICE, C_STATUS, true);
    addField(q, "Help needed", K_TEXT, 0, true);
}

int nextId(const Module &m) {
    int best = 0;
    for (size_t i = 0; i < m.rows.size(); i++) {
        int id = atoi(m.rows[i][0].c_str());
        if (id > best) best = id;
    }
    return best + 1;
}

// first-run sample data so the program is not empty
void seedContact(Module &m, const string &name, const string &cat, const string &num, const string &note) {
    vector<string> r;
    r.push_back(toStr(nextId(m)));
    r.push_back(name); r.push_back(cat); r.push_back(num); r.push_back(note);
    r.push_back(today());
    m.rows.push_back(r);
}

void seedResource(Module &m, const string &item, const string &cat, const string &qty,
                  const string &unit, const string &place) {
    vector<string> r;
    r.push_back(toStr(nextId(m)));
    r.push_back(item); r.push_back(cat); r.push_back(qty); r.push_back(unit); r.push_back(place);
    r.push_back(today());
    m.rows.push_back(r);
}

void loadAll() {
    bool existed[M_COUNT];
    for (int i = 0; i < M_COUNT; i++) existed[i] = loadModule(mods[i]);

    if (!existed[M_CONTACT]) {
        Module &c = mods[M_CONTACT];
        seedContact(c, "Police (Madadgar)", "Police", "15", "Police emergency line");
        seedContact(c, "Fire Brigade", "Fire", "16", "Fire emergencies");
        seedContact(c, "Rescue 1122", "Rescue", "1122", "Emergency rescue service");
        seedContact(c, "Edhi Foundation ambulance", "Rescue", "115", "Ambulance service");
        seedContact(c, "NDMA helpline", "Government", "051 111 157 157", "National Disaster Management Authority");
        saveModule(c);
    }
    if (!existed[M_RESOURCE]) {
        Module &r = mods[M_RESOURCE];
        seedResource(r, "Bottled water", "Drinking water", "500", "litres", "Central depot");
        seedResource(r, "Food packs", "Food", "300", "packs", "Central depot");
        seedResource(r, "First-aid kits", "Medicines", "80", "kits", "Medical store");
        seedResource(r, "Blankets", "Clothes", "150", "pieces", "Central depot");
        seedResource(r, "Tents", "Emergency supplies", "25", "tents", "Warehouse B");
        saveModule(r);
    }
}

/* ======================= input and display ======================= */

// Asks for one field until a valid value is typed.
// When editing, pressing Enter keeps the old value.
string askField(const Field &f, const string &current, bool editing) {
    while (true) {
        if (f.kind == K_CHOICE) {
            const vector<string> &opts = CHOICES[f.choiceSet];
            cout << f.label << ":\n";
            for (size_t i = 0; i < opts.size(); i++) cout << "   " << (i + 1) << ". " << opts[i] << "\n";
            cout << "   Choose number";
            if (editing) cout << " (Enter = keep \"" << current << "\")";
            cout << ": ";
            string s = readLine();
            if (editing && s.empty()) return current;
            if (validNumber(s)) {
                int n = atoi(s.c_str());
                if (n >= 1 && n <= (int)opts.size()) return opts[n - 1];
            }
            cout << "   Invalid choice. Try again.\n";
            continue;
        }

        cout << f.label;
        if (editing) cout << " [" << current << "]";
        cout << ": ";
        string s = noBar(readLine());

        if (s.empty()) {
            if (editing) return current;
            if (f.required) {
                cout << "   This field is required.\n";
                continue;
            }
            return "-";
        }
        if (f.kind == K_PHONE && !validPhone(s)) {
            cout << "   Use 3 to 20 characters: digits, +, -, ( ) and spaces only.\n";
            continue;
        }
        if (f.kind == K_NUMBER && !validNumber(s)) {
            cout << "   Enter a whole number (0 or more).\n";
            continue;
        }
        return s;
    }
}

void showRecord(const Module &m, const vector<string> &r) {
    cout << "----------------------------------------\n";
    cout << " ID: " << r[0] << "     Registered: " << r[r.size() - 1] << "\n";
    for (size_t i = 0; i < m.fields.size(); i++)
        cout << "   " << m.fields[i].label << ": " << r[i + 1] << "\n";
}

int findById(const Module &m, const string &idText) {
    if (!validNumber(idText)) return -1;
    int id = atoi(idText.c_str());
    for (size_t i = 0; i < m.rows.size(); i++)
        if (atoi(m.rows[i][0].c_str()) == id) return (int)i;
    return -1;
}

/* ======================= module actions ======================= */

void addRecord(Module &m) {
    cout << "\n=== Add " << m.singular << " ===\n";
    vector<string> r;
    r.push_back(toStr(nextId(m)));
    for (size_t i = 0; i < m.fields.size(); i++) r.push_back(askField(m.fields[i], "", false));
    r.push_back(today());
    m.rows.push_back(r);
    saveModule(m);
    cout << "\nSaved. " << m.singular << " added with ID " << r[0] << ".\n";
}

void viewAll(const Module &m) {
    cout << "\n=== " << m.title << " (" << m.rows.size() << ") ===\n";
    if (m.rows.empty()) {
        cout << "No records yet.\n";
        return;
    }
    for (size_t i = 0; i < m.rows.size(); i++) showRecord(m, m.rows[i]);
    cout << "----------------------------------------\n";
}

void searchRecords(const Module &m) {
    cout << "\nSearch word: ";
    string key = lower(readLine());
    if (key.empty()) {
        cout << "Nothing to search.\n";
        return;
    }
    int found = 0;
    for (size_t i = 0; i < m.rows.size(); i++) {
        bool hit = false;
        for (size_t j = 0; j < m.rows[i].size(); j++)
            if (lower(m.rows[i][j]).find(key) != string::npos) hit = true;
        if (hit) {
            showRecord(m, m.rows[i]);
            found++;
        }
    }
    if (found == 0) cout << "No matching records.\n";
    else cout << "----------------------------------------\n" << found << " record(s) found.\n";
}

void editRecord(Module &m) {
    if (m.rows.empty()) {
        cout << "\nNo records to edit.\n";
        return;
    }
    cout << "\nEnter the ID to edit: ";
    int idx = findById(m, readLine());
    if (idx < 0) {
        cout << "No record with that ID.\n";
        return;
    }
    showRecord(m, m.rows[idx]);
    cout << "\nPress Enter to keep the old value of a field.\n";
    for (size_t i = 0; i < m.fields.size(); i++)
        m.rows[idx][i + 1] = askField(m.fields[i], m.rows[idx][i + 1], true);
    saveModule(m);
    cout << "\nRecord updated.\n";
}

void deleteRecord(Module &m) {
    if (m.rows.empty()) {
        cout << "\nNo records to delete.\n";
        return;
    }
    cout << "\nEnter the ID to delete: ";
    int idx = findById(m, readLine());
    if (idx < 0) {
        cout << "No record with that ID.\n";
        return;
    }
    showRecord(m, m.rows[idx]);
    cout << "\nDelete this record permanently? (y/n): ";
    string a = lower(readLine());
    if (a == "y" || a == "yes") {
        m.rows.erase(m.rows.begin() + idx);
        saveModule(m);
        cout << "Record deleted.\n";
    } else {
        cout << "Cancelled. Nothing was deleted.\n";
    }
}

void moduleMenu(Module &m) {
    while (true) {
        cout << "\n========== " << m.title << " ==========\n";
        cout << "1. Add " << m.singular << "\n";
        cout << "2. View all\n";
        cout << "3. Search\n";
        cout << "4. Edit\n";
        cout << "5. Delete\n";
        cout << "0. Back to main menu\n";
        int c = readMenu(0, 5);
        if (c == 0) return;
        if (c == 1) addRecord(m);
        else if (c == 2) viewAll(m);
        else if (c == 3) searchRecords(m);
        else if (c == 4) editRecord(m);
        else if (c == 5) deleteRecord(m);
        pauseScreen();
    }
}

/* ======================= report ======================= */

int countWhere(const Module &m, size_t col, const string &value) {
    int n = 0;
    for (size_t i = 0; i < m.rows.size(); i++)
        if (m.rows[i][col] == value) n++;
    return n;
}

long totalUnits() {
    long units = 0;
    const Module &res = mods[M_RESOURCE];
    for (size_t i = 0; i < res.rows.size(); i++) units += atol(res.rows[i][3].c_str());
    return units;
}

int completionRate() {
    int total = (int)mods[M_RESCUE].rows.size();
    int done = countWhere(mods[M_RESCUE], 4, "Completed");
    return total ? done * 100 / total : 0;
}

void generateReport() {
    ostringstream o;
    o << "SMART DISASTER MANAGEMENT SYSTEM - REPORT\n";
    o << "Generated: " << today() << "\n\n";

    o << "Records\n";
    for (int i = 0; i < M_COUNT; i++) o << "  " << mods[i].title << ": " << mods[i].rows.size() << "\n";

    o << "\nTotal resource units in stock: " << totalUnits() << "\n";

    o << "\nDisasters by severity\n";
    for (size_t i = 0; i < CHOICES[C_LEVELS].size(); i++)
        o << "  " << CHOICES[C_LEVELS][i] << ": " << countWhere(mods[M_DISASTER], 4, CHOICES[C_LEVELS][i]) << "\n";

    o << "\nRescue requests by status\n";
    for (size_t i = 0; i < CHOICES[C_STATUS].size(); i++)
        o << "  " << CHOICES[C_STATUS][i] << ": " << countWhere(mods[M_RESCUE], 4, CHOICES[C_STATUS][i]) << "\n";

    o << "  Completion rate: " << completionRate() << "%\n";

    cout << "\n" << o.str();
    ofstream f("report.txt");
    if (f) {
        f << o.str();
        cout << "\nThe report was also saved in report.txt\n";
    }
}

// The website page (HTML, CSS and JavaScript) that the server sends to the browser.
const char *WEB_PAGE =
"<!doctype html>\n"
"<html lang=\"en\">\n"
"<head>\n"
"<meta charset=\"utf-8\">\n"
"<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
"<title>Smart Disaster Management System</title>\n"
"<style>\n"
":root{--bg:#f3f5f8;--sf:#fff;--ink:#101b2b;--mu:#637185;--ln:#e1e6ed;--ac:#0a7d8c;--acs:#dff3f5;--side:#0c1b2e;--low:#2a8a54;--med:#b27a00;--high:#d2570f;--crit:#c4281f;color-scheme:light}\n"
":root[data-theme=dark]{--bg:#0a1017;--sf:#111a25;--ink:#e8edf3;--mu:#8c9bad;--ln:#223041;--ac:#3cc3d4;--acs:#11323a;--side:#080f18;--low:#5fcb8b;--med:#e6b94c;--high:#f29158;--crit:#f47f77;color-scheme:dark}\n"
"*{box-sizing:border-box}\n"
"body{margin:0;background:var(--bg);color:var(--ink);font:14.5px/1.5 system-ui,-apple-system,\"Segoe UI\",Roboto,sans-serif}\n"
"button,input,select,textarea{font:inherit;color:inherit}\n"
".side{position:fixed;inset:0 auto 0 0;width:236px;background:var(--side);color:#c4d0de;padding:20px 14px;overflow-y:auto;display:flex;flex-direction:column}\n"
".brand{color:#fff;font-weight:800;font-size:1rem;line-height:1.2;padding:0 8px 18px}\n"
".brand small{display:block;font-weight:400;font-size:.72rem;opacity:.7}\n"
".side a{display:block;padding:10px 12px;border-radius:8px;color:inherit;text-decoration:none;font-weight:500;margin-bottom:3px}\n"
".side a:hover{background:rgba(255,255,255,.07);color:#fff}\n"
".side a.on{background:#16304d;color:#fff}\n"
".stop{margin-top:auto;background:transparent;color:#f6b1ab;border-color:rgba(255,255,255,.2)}\n"
".main{margin-left:236px;padding:0 24px 48px;max-width:1300px}\n"
".top{position:sticky;top:0;background:var(--bg);display:flex;flex-wrap:wrap;gap:10px;align-items:center;justify-content:space-between;padding:18px 0 14px;z-index:2}\n"
".top h1{margin:0;font-size:1.45rem}\n"
".top p{margin:2px 0 0;color:var(--mu);font-size:.86rem}\n"
".btn{border:1px solid var(--ln);background:var(--sf);border-radius:8px;padding:7px 15px;min-height:36px;cursor:pointer;font-weight:500}\n"
".btn:hover{border-color:var(--mu)}\n"
".btn.p{background:var(--ac);border-color:var(--ac);color:var(--bg);font-weight:600}\n"
".btn.s{min-height:28px;padding:2px 10px;font-size:.82rem}\n"
".btn.d{color:var(--crit)}\n"
".info{background:var(--acs);color:var(--ac);border-radius:8px;padding:10px 14px;margin-top:14px}\n"
".warn{background:#fbe0dd;color:#7a1a14;border-radius:8px;padding:10px 14px;margin-top:14px}\n"
".card{background:var(--sf);border:1px solid var(--ln);border-radius:12px;padding:16px;margin-bottom:16px}\n"
".card h2{margin:0 0 12px;font-size:1.05rem}\n"
".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px;margin-bottom:16px}\n"
".st{background:var(--sf);border:1px solid var(--ln);border-radius:12px;padding:14px}\n"
".st b{display:block;font-size:1.7rem;color:var(--ac)}\n"
".st span{color:var(--mu);font-size:.84rem}\n"
".two{display:grid;grid-template-columns:repeat(auto-fit,minmax(280px,1fr));gap:16px}\n"
".bar{display:flex;align-items:center;gap:10px;margin:7px 0}\n"
".bar>span:first-child{width:110px;font-size:.88rem}\n"
".bar i{display:block;height:12px;border-radius:6px;background:var(--ac);min-width:3px}\n"
".tools{display:flex;gap:10px;flex-wrap:wrap;margin-bottom:12px}\n"
".tools input{flex:1;min-width:180px;padding:8px 12px;border:1px solid var(--ln);border-radius:8px;background:var(--sf)}\n"
".tw{overflow-x:auto}\n"
"table{width:100%;border-collapse:collapse}\n"
"th,td{text-align:left;padding:9px 8px;border-bottom:1px solid var(--ln);vertical-align:top}\n"
"th{font-size:.74rem;text-transform:uppercase;color:var(--mu);white-space:nowrap}\n"
".pill{padding:2px 10px;border-radius:12px;font-size:.78rem;white-space:nowrap;background:var(--acs);color:var(--ac);font-weight:600}\n"
".pill.Low,.pill.Completed{color:var(--low)}.pill.Medium,.pill.InProgress{color:var(--med)}.pill.High{color:var(--high)}.pill.Critical,.pill.Pending{color:var(--crit)}\n"
".empty{color:var(--mu);padding:18px 0}\n"
"dialog{border:1px solid var(--ln);border-radius:14px;background:var(--sf);color:var(--ink);padding:20px;width:min(520px,94vw)}\n"
"dialog::backdrop{background:rgba(0,0,0,.45)}\n"
"dialog h3{margin:0 0 12px}\n"
"label{display:block;font-size:.82rem;color:var(--mu);margin-top:10px}\n"
"label input,label select,label textarea{display:block;width:100%;margin-top:4px;padding:8px 10px;border:1px solid var(--ln);border-radius:8px;background:var(--bg)}\n"
".foot{display:flex;gap:10px;align-items:center;justify-content:flex-end;margin-top:16px}\n"
".err{color:var(--crit);font-size:.84rem;margin-right:auto}\n"
"@media(max-width:760px){.side{position:static;width:auto;flex-direction:row;overflow-x:auto;gap:4px;padding:10px}.brand{display:none}.side a{white-space:nowrap;margin:0}.stop{margin:0 0 0 auto;white-space:nowrap}.main{margin:0;padding:0 14px 40px}.top{position:static}}\n"
"</style>\n"
"</head>\n"
"<body>\n"
"<aside class=\"side\"><div class=\"brand\">Disaster<br>Management<small>Connected to the C++ program</small></div><nav id=\"nav\"></nav><button class=\"btn stop\" id=\"stop\" type=\"button\">Stop server</button></aside>\n"
"<div class=\"main\">\n"
"  <div class=\"warn\" id=\"msg\" hidden></div>\n"
"  <div class=\"info\" id=\"info\" hidden></div>\n"
"  <div class=\"top\">\n"
"    <div><h1 id=\"ttl\">Main menu</h1><p id=\"sub\"></p></div>\n"
"    <div><button class=\"btn\" id=\"login\" type=\"button\" hidden>Admin login</button> <button class=\"btn\" id=\"theme\" type=\"button\">Theme</button> <button class=\"btn p\" id=\"add\" type=\"button\" hidden></button></div>\n"
"  </div>\n"
"  <div id=\"view\"></div>\n"
"</div>\n"
"<dialog id=\"dlg\"><form id=\"form\" novalidate><h3 id=\"dh\"></h3><div id=\"fl\"></div><div class=\"foot\"><span class=\"err\" id=\"er\"></span><button class=\"btn\" type=\"button\" id=\"cx\">Cancel</button><button class=\"btn p\" type=\"submit\">Save</button></div></form></dialog>\n"
"<dialog id=\"dlg2\"><form id=\"form2\" novalidate><h3>Admin login</h3><label for=\"pw\">Admin password<input id=\"pw\" type=\"password\" autocomplete=\"current-password\"></label><div class=\"foot\"><span class=\"err\" id=\"er2\"></span><button class=\"btn\" type=\"button\" id=\"cx2\">Cancel</button><button class=\"btn p\" type=\"submit\">Log in</button></div></form></dialog>\n"
"<script>\n"
"(function () {\n"
"  \"use strict\";\n"
"  var D = null, cur = -1, confirming = null, editing = null, pending = null, PW = \"\";\n"
"  var $ = function (id) { return document.getElementById(id); };\n"
"  function esc(s) { return String(s == null ? \"\" : s).replace(/[&<>\"']/g, function (c) { return { \"&\": \"&amp;\", \"<\": \"&lt;\", \">\": \"&gt;\", '\"': \"&quot;\", \"'\": \"&#39;\" }[c]; }); }\n"
"  function cl(s) { return String(s).replace(/\\s+/g, \"\"); }\n"
"\n"
"  function api(method, url, body) {\n"
"    var o = { method: method, headers: { \"X-Requested-With\": \"sdms\" } };\n"
"    if (PW) o.headers[\"X-Password\"] = PW;\n"
"    if (body) { o.body = body; o.headers[\"Content-Type\"] = \"application/x-www-form-urlencoded\"; }\n"
"    return fetch(url, o).then(function (r) { return r.json(); });\n"
"  }\n"
"  function canEdit() { return !D.online || PW !== \"\"; }\n"
"  function fail(r) {\n"
"    function say() { $(\"msg\").hidden = false; $(\"msg\").textContent = r.error; }\n"
"    if (r.auth) { PW = \"\"; load().then(say); } else say();\n"
"  }\n"
"  function lost() { $(\"msg\").hidden = false; $(\"msg\").textContent = \"Cannot reach the C++ program. Make sure it is still running (menu option 7).\"; }\n"
"  function load() {\n"
"    return api(\"GET\", \"/api/data\").then(function (d) { D = d; $(\"msg\").hidden = true; show(); }).catch(lost);\n"
"  }\n"
"\n"
"  function drawNav() {\n"
"    var h = '<a href=\"#home\" class=\"' + (cur < 0 ? \"on\" : \"\") + '\">Main menu</a>';\n"
"    D.modules.forEach(function (m, i) { h += '<a href=\"#m' + i + '\" class=\"' + (cur === i ? \"on\" : \"\") + '\">' + esc(m.title) + \"</a>\"; });\n"
"    $(\"nav\").innerHTML = h;\n"
"  }\n"
"  function show() {\n"
"    if (!D) return;\n"
"    var v = location.hash.slice(1);\n"
"    cur = /^m[0-4]$/.test(v) ? Number(v.charAt(1)) : -1;\n"
"    confirming = null;\n"
"    drawNav();\n"
"    $(\"stop\").hidden = D.online;\n"
"    $(\"login\").hidden = !D.online;\n"
"    $(\"login\").textContent = PW ? \"Log out\" : \"Admin login\";\n"
"    $(\"info\").hidden = !D.online;\n"
"    $(\"info\").textContent = PW ? \"Logged in as admin: you can add, edit and delete records.\" : \"Viewing only. Log in as admin to add, edit or delete, and to see victim and rescue details.\";\n"
"    if (cur < 0) { $(\"ttl\").textContent = \"Main menu\"; $(\"sub\").textContent = \"Overview of all records\"; $(\"add\").hidden = true; drawHome(); }\n"
"    else {\n"
"      var m = D.modules[cur];\n"
"      $(\"ttl\").textContent = m.title; $(\"sub\").textContent = \"Changes here are saved by the C++ program\"; $(\"add\").hidden = !canEdit() || m.locked; $(\"add\").textContent = \"+ Add \" + m.singular;\n"
"      drawModule();\n"
"      if (pending === cur) { pending = null; if (canEdit() && !m.locked) openForm(null); }\n"
"    }\n"
"  }\n"
"\n"
"  function bars(title, labels, counts) {\n"
"    var peak = Math.max.apply(null, counts.concat([1])), h = '<div class=\"card\"><h2>' + esc(title) + \"</h2>\";\n"
"    labels.forEach(function (l, i) { h += '<div class=\"bar\"><span>' + esc(l) + '</span><i style=\"width:' + Math.round(counts[i] / peak * 60) + '%\"></i><span>' + counts[i] + \"</span></div>\"; });\n"
"    return h + \"</div>\";\n"
"  }\n"
"  function countCol(mi, col, val) { return D.modules[mi].rows.filter(function (r) { return r[col] === val; }).length; }\n"
"  function drawHome() {\n"
"    var M = D.modules, can = canEdit(), units = 0, h = \"\";\n"
"    if (can) {\n"
"      h += '<div class=\"card\"><h2>Quick add</h2><div class=\"tools\">';\n"
"      M.forEach(function (m, i) { h += '<button class=\"btn p\" data-quick=\"' + i + '\" type=\"button\">+ Add ' + esc(m.singular) + \"</button>\"; });\n"
"      h += \"</div></div>\";\n"
"    }\n"
"    M[3].rows.forEach(function (r) { units += Number(r[3]) || 0; });\n"
"    h += '<div class=\"grid\">';\n"
"    M.forEach(function (m) { h += '<div class=\"st\"><b>' + m.count + \"</b><span>\" + esc(m.title) + \"</span></div>\"; });\n"
"    h += '<div class=\"st\"><b>' + units + \"</b><span>Resource units in stock</span></div>\";\n"
"    if (!M[4].locked) {\n"
"      var done = countCol(4, 4, \"Completed\");\n"
"      h += '<div class=\"st\"><b>' + (M[4].rows.length ? Math.round(done * 100 / M[4].rows.length) : 0) + \"%</b><span>Rescue completion rate</span></div>\";\n"
"    }\n"
"    h += '</div><div class=\"two\">';\n"
"    var lv = M[0].fields[3].options, st = M[4].fields[3].options, ty = M[0].fields[2].options, rc = M[3].fields[1].options;\n"
"    h += bars(\"Disasters by severity\", lv, lv.map(function (o) { return countCol(0, 4, o); }));\n"
"    if (!M[4].locked) h += bars(\"Rescue request status\", st, st.map(function (o) { return countCol(4, 4, o); }));\n"
"    h += bars(\"Disasters by type\", ty, ty.map(function (o) { return countCol(0, 3, o); }));\n"
"    h += bars(\"Resources by category (units)\", rc, rc.map(function (o) { var n = 0; M[3].rows.forEach(function (r) { if (r[2] === o) n += Number(r[3]) || 0; }); return n; }));\n"
"    $(\"view\").innerHTML = h + \"</div>\";\n"
"  }\n"
"\n"
"  function drawModule() {\n"
"    var m = D.modules[cur], can = canEdit();\n"
"    if (m.locked) {\n"
"      $(\"view\").innerHTML = '<div class=\"card\"><h2>' + esc(m.title) + \" (\" + m.count + ')</h2><div class=\"empty\">These records contain personal details. Log in as admin to see them.</div></div>';\n"
"      return;\n"
"    }\n"
"    var h = '<div class=\"card\"><div class=\"tools\"><input id=\"q\" type=\"search\" placeholder=\"Search...\" aria-label=\"Search\">' + (can ? '<button class=\"btn p\" id=\"add2\" type=\"button\">+ Add ' + esc(m.singular) + \"</button>\" : \"\") + \"</div>\";\n"
"    h += '<div class=\"tw\"><table><thead><tr>' + (can ? \"<th>Actions</th>\" : \"\") + \"<th>ID</th>\";\n"
"    m.fields.forEach(function (f) { h += \"<th>\" + esc(f.label) + \"</th>\"; });\n"
"    h += '<th>Registered</th></tr></thead><tbody id=\"tb\"></tbody></table></div></div>';\n"
"    $(\"view\").innerHTML = h;\n"
"    $(\"q\").addEventListener(\"input\", fill);\n"
"    if (can) $(\"add2\").addEventListener(\"click\", function () { openForm(null); });\n"
"    fill();\n"
"  }\n"
"  function cell(f, v, j) {\n"
"    if (f.kind === 3) return '<span class=\"pill ' + esc(cl(v)) + '\">' + esc(v) + \"</span>\";\n"
"    if (f.kind === 1) return '<a href=\"tel:' + esc(v.replace(/[^0-9+]/g, \"\")) + '\" style=\"color:var(--ac)\">' + esc(v) + \"</a>\";\n"
"    return j === 0 ? \"<strong>\" + esc(v) + \"</strong>\" : esc(v);\n"
"  }\n"
"  function fill() {\n"
"    var m = D.modules[cur], can = canEdit(), q = ($(\"q\") ? $(\"q\").value : \"\").trim().toLowerCase(), h = \"\";\n"
"    m.rows.filter(function (r) { return !q || r.join(\" \").toLowerCase().indexOf(q) > -1; }).slice().reverse().forEach(function (r) {\n"
"      var acts = confirming === r[0]\n"
"        ? 'Sure? <button class=\"btn s d\" data-yes=\"' + esc(r[0]) + '\">Yes</button> <button class=\"btn s\" data-no=\"1\">No</button>'\n"
"        : '<button class=\"btn s\" data-edit=\"' + esc(r[0]) + '\">Edit</button> <button class=\"btn s d\" data-del=\"' + esc(r[0]) + '\">Delete</button>';\n"
"      h += \"<tr>\" + (can ? '<td style=\"white-space:nowrap\">' + acts + \"</td>\" : \"\") + \"<td>#\" + esc(r[0]) + \"</td>\";\n"
"      m.fields.forEach(function (f, j) { h += \"<td>\" + cell(f, r[j + 1], j) + \"</td>\"; });\n"
"      h += \"<td>\" + esc(r[r.length - 1]) + \"</td></tr>\";\n"
"    });\n"
"    $(\"tb\").innerHTML = h || '<tr><td colspan=\"' + (m.fields.length + 2 + (can ? 1 : 0)) + '\" class=\"empty\">No records found.</td></tr>';\n"
"  }\n"
"\n"
"  $(\"view\").addEventListener(\"click\", function (e) {\n"
"    var b = e.target.closest(\"button\"); if (!b) return;\n"
"    if (b.dataset.quick) { pending = Number(b.dataset.quick); location.hash = \"#m\" + pending; return; }\n"
"    if (cur < 0) return;\n"
"    var rows = D.modules[cur].rows;\n"
"    if (b.dataset.edit) openForm(rows.filter(function (r) { return r[0] === b.dataset.edit; })[0]);\n"
"    else if (b.dataset.del) { confirming = b.dataset.del; fill(); }\n"
"    else if (b.dataset.no) { confirming = null; fill(); }\n"
"    else if (b.dataset.yes) {\n"
"      api(\"POST\", \"/api/delete?m=\" + cur + \"&id=\" + encodeURIComponent(b.dataset.yes)).then(function (r) {\n"
"        confirming = null;\n"
"        if (!r.ok) fail(r); else load();\n"
"      }).catch(lost);\n"
"    }\n"
"  });\n"
"\n"
"  function openForm(rec) {\n"
"    var m = D.modules[cur], h = \"\";\n"
"    editing = rec || null;\n"
"    $(\"dh\").textContent = (rec ? \"Edit \" : \"Add \") + m.singular;\n"
"    m.fields.forEach(function (f, i) {\n"
"      var v = rec ? rec[i + 1] : \"\"; if (rec && v === \"-\" && !f.req) v = \"\";\n"
"      h += '<label for=\"f' + i + '\">' + esc(f.label);\n"
"      if (f.kind === 3) { h += '<select id=\"f' + i + '\">'; f.options.forEach(function (o) { h += \"<option\" + (o === v ? \" selected\" : \"\") + \">\" + esc(o) + \"</option>\"; }); h += \"</select>\"; }\n"
"      else if (f.kind === 0 && !f.req) h += '<textarea id=\"f' + i + '\" rows=\"3\" maxlength=\"200\">' + esc(v) + \"</textarea>\";\n"
"      else h += '<input id=\"f' + i + '\" maxlength=\"80\" type=\"' + (f.kind === 2 ? \"number\" : f.kind === 1 ? \"tel\" : \"text\") + '\"' + (f.kind === 2 ? ' min=\"0\"' : \"\") + ' value=\"' + esc(v) + '\">';\n"
"      h += \"</label>\";\n"
"    });\n"
"    $(\"fl\").innerHTML = h; $(\"er\").textContent = \"\";\n"
"    $(\"dlg\").showModal();\n"
"  }\n"
"  $(\"add\").addEventListener(\"click\", function () { openForm(null); });\n"
"  $(\"cx\").addEventListener(\"click\", function () { $(\"dlg\").close(); });\n"
"  $(\"form\").addEventListener(\"submit\", function (e) {\n"
"    e.preventDefault();\n"
"    var m = D.modules[cur], p = new URLSearchParams();\n"
"    m.fields.forEach(function (f, i) { p.append(\"f\" + i, $(\"f\" + i).value); });\n"
"    var url = editing ? \"/api/edit?m=\" + cur + \"&id=\" + encodeURIComponent(editing[0]) : \"/api/add?m=\" + cur;\n"
"    api(\"POST\", url, p.toString()).then(function (r) {\n"
"      if (!r.ok) { if (r.auth) { $(\"dlg\").close(); fail(r); } else $(\"er\").textContent = r.error; return; }\n"
"      $(\"dlg\").close(); load();\n"
"    }).catch(function () { $(\"er\").textContent = \"Cannot reach the C++ program.\"; });\n"
"  });\n"
"\n"
"  $(\"login\").addEventListener(\"click\", function () {\n"
"    if (PW) { PW = \"\"; load(); return; }\n"
"    $(\"pw\").value = \"\"; $(\"er2\").textContent = \"\"; $(\"dlg2\").showModal();\n"
"  });\n"
"  $(\"cx2\").addEventListener(\"click\", function () { $(\"dlg2\").close(); });\n"
"  $(\"form2\").addEventListener(\"submit\", function (e) {\n"
"    e.preventDefault();\n"
"    PW = $(\"pw\").value;\n"
"    api(\"POST\", \"/api/login\").then(function (r) {\n"
"      if (!r.ok) { PW = \"\"; $(\"er2\").textContent = r.error; return; }\n"
"      $(\"dlg2\").close(); load();\n"
"    }).catch(function () { PW = \"\"; $(\"er2\").textContent = \"Cannot reach the server.\"; });\n"
"  });\n"
"\n"
"  $(\"stop\").addEventListener(\"click\", function () {\n"
"    if (!confirm(\"Stop the server? The C++ program goes back to its menu. All data is already saved.\")) return;\n"
"    api(\"POST\", \"/api/quit\").then(function () {\n"
"      document.body.innerHTML = '<div style=\"font:16px system-ui;padding:40px;max-width:560px;margin:auto\"><h2>Server stopped</h2><p>You can close this tab and go back to the C++ program. Choose option 7 again to reopen the website.</p></div>';\n"
"    }).catch(lost);\n"
"  });\n"
"\n"
"  function theme(t) { document.documentElement.setAttribute(\"data-theme\", t); }\n"
"  theme(window.matchMedia && matchMedia(\"(prefers-color-scheme: dark)\").matches ? \"dark\" : \"light\");\n"
"  $(\"theme\").addEventListener(\"click\", function () { theme(document.documentElement.getAttribute(\"data-theme\") === \"dark\" ? \"light\" : \"dark\"); });\n"
"\n"
"  window.addEventListener(\"hashchange\", show);\n"
"  load();\n"
"})();\n"
"</script>\n"
"</body>\n"
"</html>\n";

/* ======================= website (small local web server) ======================= */
// Option 7 starts a tiny web server that only listens on this computer
// (http://localhost:8080). The page in WEB_PAGE talks to it, so Add / Edit /
// Delete done in the browser are saved by this program in the same .txt files.
// On Windows the network library (ws2_32.dll) is loaded while the program runs,
// so no extra linker setting is needed.

#ifdef _WIN32
typedef SOCKET sock_t;
const sock_t BAD_SOCK = INVALID_SOCKET;

typedef int    (__stdcall *FnStartup)(WORD, LPWSADATA);
typedef int    (__stdcall *FnCleanup)(void);
typedef SOCKET (__stdcall *FnSocket)(int, int, int);
typedef int    (__stdcall *FnSetOpt)(SOCKET, int, int, const char *, int);
typedef int    (__stdcall *FnBind)(SOCKET, const struct sockaddr *, int);
typedef int    (__stdcall *FnListen)(SOCKET, int);
typedef SOCKET (__stdcall *FnAccept)(SOCKET, struct sockaddr *, int *);
typedef int    (__stdcall *FnRecv)(SOCKET, char *, int, int);
typedef int    (__stdcall *FnSend)(SOCKET, const char *, int, int);
typedef int    (__stdcall *FnClose)(SOCKET);

static HMODULE   wsLib = NULL;
static FnStartup p_startup = NULL;
static FnCleanup p_cleanup = NULL;
static FnSocket  p_socket = NULL;
static FnSetOpt  p_setopt = NULL;
static FnBind    p_bind = NULL;
static FnListen  p_listen = NULL;
static FnAccept  p_accept = NULL;
static FnRecv    p_recv = NULL;
static FnSend    p_send = NULL;
static FnClose   p_close = NULL;

bool netStart() {
    wsLib = LoadLibraryA("ws2_32.dll");
    if (!wsLib) return false;
    p_startup = (FnStartup)GetProcAddress(wsLib, "WSAStartup");
    p_cleanup = (FnCleanup)GetProcAddress(wsLib, "WSACleanup");
    p_socket  = (FnSocket)GetProcAddress(wsLib, "socket");
    p_setopt  = (FnSetOpt)GetProcAddress(wsLib, "setsockopt");
    p_bind    = (FnBind)GetProcAddress(wsLib, "bind");
    p_listen  = (FnListen)GetProcAddress(wsLib, "listen");
    p_accept  = (FnAccept)GetProcAddress(wsLib, "accept");
    p_recv    = (FnRecv)GetProcAddress(wsLib, "recv");
    p_send    = (FnSend)GetProcAddress(wsLib, "send");
    p_close   = (FnClose)GetProcAddress(wsLib, "closesocket");
    if (!p_startup || !p_cleanup || !p_socket || !p_setopt || !p_bind || !p_listen ||
        !p_accept || !p_recv || !p_send || !p_close) return false;
    WSADATA wsa;
    return p_startup(MAKEWORD(2, 2), &wsa) == 0;
}
void netStop() { if (p_cleanup) p_cleanup(); }
sock_t netSocket() { return p_socket(AF_INET, SOCK_STREAM, 0); }
bool netBind(sock_t s, int port) {
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = (unsigned short)(((port & 0xFF) << 8) | ((port >> 8) & 0xFF));   // network byte order
    a.sin_addr.s_addr = g_listenAll ? 0 : 0x0100007F;                              // 127.0.0.1 only, unless shared
    return p_bind(s, (const struct sockaddr *)&a, (int)sizeof(a)) == 0;
}
bool netListen(sock_t s) { return p_listen(s, 8) == 0; }
sock_t netAccept(sock_t s) { return p_accept(s, NULL, NULL); }
void netTimeout(sock_t s, int ms) {
    DWORD t = (DWORD)ms;
    p_setopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&t, (int)sizeof(t));
}
int netRecv(sock_t s, char *buf, int len) { return p_recv(s, buf, len, 0); }
int netSend(sock_t s, const char *buf, int len) { return p_send(s, buf, len, 0); }
void netClose(sock_t s) { p_close(s); }
#else
typedef int sock_t;
const sock_t BAD_SOCK = -1;
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

bool netStart() { return true; }
void netStop() {}
sock_t netSocket() {
    sock_t s = socket(AF_INET, SOCK_STREAM, 0);
    int on = 1;
    if (s != BAD_SOCK) setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    return s;
}
bool netBind(sock_t s, int port) {
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)port);
    a.sin_addr.s_addr = htonl(g_listenAll ? INADDR_ANY : INADDR_LOOPBACK);          // 127.0.0.1 only, unless shared
    return bind(s, (const struct sockaddr *)&a, sizeof(a)) == 0;
}
bool netListen(sock_t s) { return listen(s, 8) == 0; }
sock_t netAccept(sock_t s) { return accept(s, NULL, NULL); }
void netTimeout(sock_t s, int ms) {
    struct timeval t;
    t.tv_sec = ms / 1000;
    t.tv_usec = (ms % 1000) * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof(t));
}
int netRecv(sock_t s, char *buf, int len) { return (int)recv(s, buf, len, 0); }
int netSend(sock_t s, const char *buf, int len) { return (int)send(s, buf, len, MSG_NOSIGNAL); }
void netClose(sock_t s) { close(s); }
#endif

bool netSendAll(sock_t s, const string &data) {
    size_t sent = 0;
    while (sent < data.size()) {
        int n = netSend(s, data.c_str() + sent, (int)(data.size() - sent));
        if (n <= 0) return false;
        sent += (size_t)n;
    }
    return true;
}

/* ---- text helpers for the web side ---- */

string urlDecode(const string &s) {
    string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '+') {
            o += ' ';
        } else if (s[i] == '%' && i + 2 < s.size() && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) {
            o += (char)strtol(s.substr(i + 1, 2).c_str(), NULL, 16);
            i += 2;
        } else {
            o += s[i];
        }
    }
    return o;
}

// reads one value from "a=1&b=2" style text (a URL query or a form body)
string formParam(const string &data, const string &name) {
    size_t pos = 0;
    while (pos <= data.size()) {
        size_t amp = data.find('&', pos);
        if (amp == string::npos) amp = data.size();
        string pair = data.substr(pos, amp - pos);
        size_t eq = pair.find('=');
        string key = urlDecode(eq == string::npos ? pair : pair.substr(0, eq));
        if (key == name) return urlDecode(eq == string::npos ? string("") : pair.substr(eq + 1));
        pos = amp + 1;
    }
    return "";
}

string jsonEsc(const string &s) {
    string o;
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"') o += "\\\"";
        else if (c == '\\') o += "\\\\";
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else if (c == '\t') o += "\\t";
        else if (c < 0x20) {
            char b[8];
            sprintf(b, "\\u%04x", c);
            o += b;
        } else o += (char)c;
    }
    return o;
}

// compares passwords without stopping at the first wrong character
bool samePassword(const string &given) {
    if (g_password.empty()) return false;
    size_t n = given.size() > g_password.size() ? given.size() : g_password.size();
    unsigned char diff = (given.size() != g_password.size()) ? 1 : 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char a = i < given.size() ? (unsigned char)given[i] : 0;
        unsigned char b = i < g_password.size() ? (unsigned char)g_password[i] : 0;
        diff = (unsigned char)(diff | (a ^ b));
    }
    return diff == 0;
}

// slows down password guessing (the server handles one request at a time)
void waitOneSecond() {
#ifdef _WIN32
    Sleep(1000);
#else
    sleep(1);
#endif
}

string authErrJson() { return "{\"ok\":false,\"auth\":true,\"error\":\"Wrong or missing admin password.\"}"; }

string okJson() { return "{\"ok\":true}"; }
string errJson(const string &msg) { return "{\"ok\":false,\"error\":\"" + jsonEsc(msg) + "\"}"; }

// all modules, their field descriptions and their records, as JSON for the page
// victims and rescue requests hold personal details: when the website is shared online they
// are only sent to a visitor who has logged in with the admin password
string dataJson(bool authed) {
    ostringstream o;
    o << "{\"online\":" << (g_online ? "true" : "false") << ",\"modules\":[";
    for (int i = 0; i < M_COUNT; i++) {
        const Module &m = mods[i];
        bool locked = g_online && !authed && (i == M_VICTIM || i == M_RESCUE);
        if (i) o << ",";
        o << "{\"count\":" << m.rows.size() << ",\"locked\":" << (locked ? "true" : "false")
          << ",\"title\":\"" << jsonEsc(m.title) << "\",\"singular\":\"" << jsonEsc(m.singular) << "\",\"fields\":[";
        for (size_t j = 0; j < m.fields.size(); j++) {
            const Field &f = m.fields[j];
            if (j) o << ",";
            o << "{\"label\":\"" << jsonEsc(f.label) << "\",\"kind\":" << f.kind
              << ",\"req\":" << (f.required ? "true" : "false") << ",\"options\":[";
            if (f.kind == K_CHOICE) {
                const vector<string> &opts = CHOICES[f.choiceSet];
                for (size_t k = 0; k < opts.size(); k++) {
                    if (k) o << ",";
                    o << "\"" << jsonEsc(opts[k]) << "\"";
                }
            }
            o << "]}";
        }
        o << "],\"rows\":[";
        for (size_t r = 0; r < m.rows.size() && !locked; r++) {
            if (r) o << ",";
            o << "[";
            for (size_t k = 0; k < m.rows[r].size(); k++) {
                if (k) o << ",";
                o << "\"" << jsonEsc(m.rows[r][k]) << "\"";
            }
            o << "]";
        }
        o << "]}";
    }
    o << "]}";
    return o.str();
}

/* ---- checking and saving what the page sends ---- */

// returns an error text, or "" when the value is fine
string checkValue(const Field &f, const string &v) {
    if (v.size() > 200) return f.label + " is too long (maximum 200 characters).";
    if (f.kind == K_CHOICE) {
        const vector<string> &opts = CHOICES[f.choiceSet];
        bool found = false;
        for (size_t i = 0; i < opts.size(); i++)
            if (opts[i] == v) found = true;
        if (!found) return f.label + " has an invalid choice.";
    }
    if (f.kind == K_PHONE && !validPhone(v))
        return f.label + ": use 3 to 20 characters (digits, +, -, ( ) and spaces only).";
    if (f.kind == K_NUMBER && !validNumber(v))
        return f.label + " must be a whole number (0 or more).";
    return "";
}

// reads f0, f1, ... from the form body; returns an error text or "" when all values are valid
string readForm(const Module &m, const string &body, vector<string> &vals) {
    for (size_t i = 0; i < m.fields.size(); i++) {
        string v = noBar(trim(formParam(body, "f" + toStr((int)i))));
        if (v.empty()) {
            if (m.fields[i].required) return m.fields[i].label + " is required.";
            v = "-";
        } else {
            string e = checkValue(m.fields[i], v);
            if (!e.empty()) return e;
        }
        vals.push_back(v);
    }
    return "";
}

string handlePost(const string &path, const string &query, const string &body, bool &running) {
    if (path == "/api/login") return okJson();     // the password was already checked by handleClient
    if (path == "/api/quit") {
        if (g_online) return errJson("The server cannot be stopped from the website when it is shared online.");
        running = false;
        return okJson();
    }
    string ms = formParam(query, "m");
    if (!validNumber(ms) || atoi(ms.c_str()) >= M_COUNT) return errJson("Unknown module.");
    Module &m = mods[atoi(ms.c_str())];

    if (path == "/api/add") {
        vector<string> vals;
        string e = readForm(m, body, vals);
        if (!e.empty()) return errJson(e);
        vector<string> r;
        r.push_back(toStr(nextId(m)));
        for (size_t i = 0; i < vals.size(); i++) r.push_back(vals[i]);
        r.push_back(today());
        m.rows.push_back(r);
        saveModule(m);
        return okJson();
    }

    int idx = findById(m, formParam(query, "id"));
    if (idx < 0) return errJson("Record not found.");

    if (path == "/api/edit") {
        vector<string> vals;
        string e = readForm(m, body, vals);
        if (!e.empty()) return errJson(e);
        for (size_t i = 0; i < vals.size(); i++) m.rows[idx][i + 1] = vals[i];
        saveModule(m);
        return okJson();
    }
    if (path == "/api/delete") {
        m.rows.erase(m.rows.begin() + idx);
        saveModule(m);
        return okJson();
    }
    return errJson("Unknown action.");
}

/* ---- HTTP ---- */

void reply(sock_t c, int code, const char *text, const char *type, const string &body) {
    ostringstream h;
    h << "HTTP/1.1 " << code << " " << text << "\r\n"
      << "Content-Type: " << type << "\r\n"
      << "Content-Length: " << body.size() << "\r\n"
      << "Cache-Control: no-store\r\n"
      << "X-Content-Type-Options: nosniff\r\n"
      << "Content-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'\r\n"
      << "Connection: close\r\n\r\n";
    netSendAll(c, h.str() + body);
}

// reads one request from the browser; false when it is broken, too big or too slow
bool readRequest(sock_t c, string &method, string &path, string &query, string &body, string &host, bool &xhr, string &pass) {
    string data;
    char buf[4096];
    size_t he = string::npos;
    while (he == string::npos) {
        int n = netRecv(c, buf, (int)sizeof(buf));
        if (n <= 0) return false;
        data.append(buf, (size_t)n);
        if (data.size() > 65536) return false;
        he = data.find("\r\n\r\n");
    }
    string head = data.substr(0, he);
    size_t le = head.find("\r\n");
    string first = head.substr(0, le);
    size_t sp1 = first.find(' ');
    if (sp1 == string::npos) return false;
    size_t sp2 = first.find(' ', sp1 + 1);
    if (sp2 == string::npos) return false;
    method = first.substr(0, sp1);
    string target = first.substr(sp1 + 1, sp2 - sp1 - 1);
    size_t q = target.find('?');
    path = target.substr(0, q);
    query = (q == string::npos) ? string("") : target.substr(q + 1);

    int clen = 0;
    size_t pos = (le == string::npos) ? head.size() : le + 2;
    while (pos < head.size()) {
        size_t e = head.find("\r\n", pos);
        if (e == string::npos) e = head.size();
        string line = head.substr(pos, e - pos);
        pos = e + 2;
        size_t colon = line.find(':');
        if (colon == string::npos) continue;
        string name = lower(line.substr(0, colon));
        string val = trim(line.substr(colon + 1));
        if (name == "host") host = val;
        else if (name == "content-length") clen = atoi(val.c_str());
        else if (name == "x-requested-with") xhr = (val == "sdms");
        else if (name == "x-password") pass = val;
    }
    if (clen < 0 || clen > 65536) return false;

    body = data.substr(he + 4);
    while ((int)body.size() < clen) {
        int n = netRecv(c, buf, (int)sizeof(buf));
        if (n <= 0) return false;
        body.append(buf, (size_t)n);
    }
    return true;
}

void handleClient(sock_t c, int port, bool &running) {
    string method, path, query, body, host, pass;
    bool xhr = false;
    if (!readRequest(c, method, path, query, body, host, xhr, pass)) return;

    // on this computer only: accept requests meant for localhost (blocks other web sites from using the server)
    if (!g_online && host != "localhost:" + toStr(port) && host != "127.0.0.1:" + toStr(port)) {
        reply(c, 403, "Forbidden", "text/plain; charset=utf-8", "Forbidden");
        return;
    }
    bool authed = !g_online || samePassword(pass);

    if (method == "GET" && path == "/") {
        reply(c, 200, "OK", "text/html; charset=utf-8", WEB_PAGE);
    } else if (method == "GET" && path == "/api/data") {
        reply(c, 200, "OK", "application/json; charset=utf-8", dataJson(authed));
    } else if (method == "GET" && path == "/favicon.ico") {
        reply(c, 204, "No Content", "text/plain", "");
    } else if (method == "POST" && path.compare(0, 5, "/api/") == 0) {
        if (!xhr) {
            reply(c, 403, "Forbidden", "text/plain; charset=utf-8", "Forbidden");
        } else if (!authed) {
            waitOneSecond();
            reply(c, 200, "OK", "application/json; charset=utf-8", authErrJson());
        } else {
            reply(c, 200, "OK", "application/json; charset=utf-8", handlePost(path, query, body, running));
        }
    } else {
        reply(c, 404, "Not Found", "text/plain; charset=utf-8", "Not found");
    }
}

void openBrowser(int port) {
    string url = "http://localhost:" + toStr(port);
#ifdef _WIN32
    string cmd = "start \"\" \"" + url + "\"";
#elif defined(__APPLE__)
    string cmd = "open " + url;
#else
    string cmd = "xdg-open " + url + " >/dev/null 2>&1 &";
#endif
    system(cmd.c_str());
}

void runWebsite(int firstPort, int lastPort, bool launchBrowser) {
    if (!netStart()) {
        cout << "\nCould not start the network system on this computer.\n";
        return;
    }
    sock_t srv = netSocket();
    if (srv == BAD_SOCK) {
        cout << "\nCould not create the server.\n";
        netStop();
        return;
    }
    int port = 0;
    for (int p = firstPort; p <= lastPort && port == 0; p++)
        if (netBind(srv, p)) port = p;
    if (port == 0 || !netListen(srv)) {
        cout << "\nCould not start the server (the port is busy).\n";
        netClose(srv);
        netStop();
        return;
    }

    cout << "\nWebsite is running on port " << port << ".\n";
    if (g_online && !g_listenAll) {
        cout << "Open it here:  http://localhost:" << port << "\n";
        cout << "To share it, open a SECOND window and run:  ngrok http " << port << "\n";
        cout << "Then send the https link that ngrok shows. Anyone can view; only the admin password allows changes.\n";
        cout << "Victim and rescue details are shown only after admin login.\n";
        cout << "To stop sharing: close ngrok and close this window.\n";
    } else if (!g_online) {
        cout << "Open it here:  http://localhost:" << port << "\n";
        cout << "Add, Edit and Delete in the browser are saved by this program.\n";
        cout << "To stop: press the 'Stop server' button on the page (or close this window).\n";
    }
    cout.flush();
    if (launchBrowser) openBrowser(port);

    bool running = true;
    int failures = 0;
    while (running && failures < 50) {
        sock_t c = netAccept(srv);
        if (c == BAD_SOCK) {
            failures++;
            continue;
        }
        netTimeout(c, 3000);
        handleClient(c, port, running);
        netClose(c);
    }
    netClose(srv);
    netStop();
    cout << "\nServer stopped. All data is saved.\n";
    cout.flush();
}

// menu option 8: the website for other people, protected by an admin password
void shareOnline() {
    cout << "\nThis lets other people open the website (for example through ngrok).\n";
    cout << "Anyone with the link can VIEW; only the admin password allows add, edit and delete.\n";
    cout << "Choose an admin password (at least 8 characters): ";
    string pw = readLine();
    if (pw.size() < 8) {
        cout << "Too short. Cancelled.\n";
        return;
    }
    g_password = pw;
    g_online = true;
    runWebsite(8080, 8089, true);
    g_online = false;
    g_password = "";
}

// "program --server": for hosting services. Settings come from environment variables:
// ADMIN_PASSWORD (required, 8+ characters), PORT (default 8080), DATA_DIR (where the .txt files go)
int runServerMode() {
    const char *pw = getenv("ADMIN_PASSWORD");
    if (!pw || strlen(pw) < 8) {
        cout << "Set the ADMIN_PASSWORD environment variable (at least 8 characters).\n";
        return 1;
    }
    g_password = pw;
    g_online = true;
    g_listenAll = true;

    const char *dir = getenv("DATA_DIR");
    if (dir && *dir)
        for (int i = 0; i < M_COUNT; i++) mods[i].file = string(dir) + "/" + mods[i].file;
    loadAll();

    const char *ps = getenv("PORT");
    int port = ps ? atoi(ps) : 8080;
    if (port <= 0 || port > 65535) port = 8080;
    runWebsite(port, port, false);
    return 1;   // only reached when the server could not start
}

/* ======================= main ======================= */

int main(int argc, char **argv) {
    initModules();
    if (argc > 1 && string(argv[1]) == "--server") return runServerMode();
    loadAll();

    while (true) {
        cout << "\n=========================================\n";
        cout << "    SMART DISASTER MANAGEMENT SYSTEM\n";
        cout << "=========================================\n";
        cout << "1. Disaster Reporting\n";
        cout << "2. Victim Registration\n";
        cout << "3. Emergency Contacts\n";
        cout << "4. Resource Management\n";
        cout << "5. Rescue Request Management\n";
        cout << "6. Generate Report (text)\n";
        cout << "7. Open Website (add / edit / delete in browser)\n";
        cout << "8. Share Website online (with admin password)\n";
        cout << "0. Exit\n";
        int c = readMenu(0, 8);
        if (c == 0) break;
        if (c >= 1 && c <= 5) moduleMenu(mods[c - 1]);
        else if (c == 6) {
            generateReport();
            pauseScreen();
        } else if (c == 7) {
            runWebsite(8080, 8089, true);
            pauseScreen();
        } else {
            shareOnline();
            pauseScreen();
        }
    }

    cout << "\nGoodbye. All data is saved.\n";
    return 0;
}
