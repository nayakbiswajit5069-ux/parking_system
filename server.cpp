/*
 * =============================================================================
 *  CTC Parking Management System — Pure C++ Backend Server
 *  No 3rd party libraries. Native Windows Winsock2 API.
 *  Dynamic Parking Slots & Dynamic Hourly Rate Supported.
 * =============================================================================
 *  Compile:  g++ -o server.exe server.cpp -lws2_32 -std=c++11 -static-libgcc -static-libstdc++
 *  Run:      server.exe
 *  Access:   http://localhost:3000
 * =============================================================================
 */

#define _WIN32_WINNT 0x0601
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <ctime>
#include <cmath>
#include <cstring>
#include <stdexcept>

// ---------------------------------------------------------------------------
// CONSTANTS & CONFIGURATION
// ---------------------------------------------------------------------------
static const int    PORT         = 3000;
static const char*  DB_FILE      = "data\\db.json";
static const char*  FRONTEND_DIR = "..\\Frontend";

// Admin Credentials
static const char* ADMIN_USER_1  = "Bishu";
static const char* ADMIN_PASS_1  = "Bishu@2007";
static const char* ADMIN_USER_2  = "admin";
static const char* ADMIN_PASS_2  = "admin123";
static const char*  ADMIN_TOKEN   = "CTCPARK_ADMIN_2026_SECRET";

// ── OTP Store (in-memory, phone -> {otp, expiry_time}) ───────────────────────
static std::map<std::string, std::pair<std::string, time_t>> g_otpStore;

// ============================================================================
//  LIGHTWEIGHT RECURSIVE JSON ENGINE
// ============================================================================

struct Json {
    enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;

    bool                         b = false;
    double                       n = 0;
    std::string                  s;
    std::vector<Json>            arr;
    std::vector<std::string>     keys;
    std::map<std::string, Json>  obj;

    Json()                       { type = Null; }
    Json(bool v)                 { type = Bool; b = v; }
    Json(double v)               { type = Num;  n = v; }
    Json(int v)                  { type = Num;  n = v; }
    Json(long long v)            { type = Num;  n = (double)v; }
    Json(const std::string& v)   { type = Str;  s = v; }
    Json(const char* v)          { type = Str;  s = v ? v : ""; }

    static Json array()  { Json j; j.type = Arr; return j; }
    static Json object() { Json j; j.type = Obj; return j; }

    void push(const Json& v) { arr.push_back(v); }
    size_t size() const      { return arr.size(); }

    Json& operator[](const std::string& k) {
        if (obj.find(k) == obj.end()) keys.push_back(k);
        return obj[k];
    }

    const Json& operator[](const std::string& k) const {
        static Json nil;
        auto it = obj.find(k);
        return it != obj.end() ? it->second : nil;
    }

    bool has(const std::string& k) const { return obj.count(k) > 0; }
    std::string str()  const { return s; }
    double      num()  const { return n; }
    bool        bl()   const { return b; }
    bool        null() const { return type == Null; }

    std::string dump(int indent = 0) const {
        std::string pad(indent * 2, ' ');
        std::string inner((indent + 1) * 2, ' ');
        switch (type) {
            case Null: return "null";
            case Bool: return b ? "true" : "false";
            case Num: {
                std::ostringstream oss;
                if (n == (long long)n) oss << (long long)n;
                else oss << n;
                return oss.str();
            }
            case Str: {
                std::string out = "\"";
                for (char c : s) {
                    if (c == '"')  out += "\\\"";
                    else if (c == '\\') out += "\\\\";
                    else if (c == '\n') out += "\\n";
                    else if (c == '\r') out += "\\r";
                    else if (c == '\t') out += "\\t";
                    else out += c;
                }
                return out + "\"";
            }
            case Arr: {
                if (arr.empty()) return "[]";
                std::string out = "[\n";
                for (size_t i = 0; i < arr.size(); i++) {
                    out += inner + arr[i].dump(indent + 1);
                    if (i + 1 < arr.size()) out += ",";
                    out += "\n";
                }
                return out + pad + "]";
            }
            case Obj: {
                if (keys.empty()) return "{}";
                std::string out = "{\n";
                for (size_t i = 0; i < keys.size(); i++) {
                    auto it = obj.find(keys[i]);
                    if (it == obj.end()) continue;
                    out += inner + "\"" + keys[i] + "\": " + it->second.dump(indent + 1);
                    if (i + 1 < keys.size()) out += ",";
                    out += "\n";
                }
                return out + pad + "}";
            }
        }
        return "null";
    }
};

struct JsonParser {
    const std::string& src;
    size_t pos = 0;

    JsonParser(const std::string& s) : src(s) {}

    void ws() {
        while (pos < src.size() && (src[pos]==' ' || src[pos]=='\t' || src[pos]=='\n' || src[pos]=='\r'))
            pos++;
    }

    std::string parseStr() {
        pos++; // skip opening quote
        std::string out;
        while (pos < src.size() && src[pos] != '"') {
            if (src[pos] == '\\') {
                pos++;
                if (pos >= src.size()) break;
                char c = src[pos++];
                if (c == '"')       out += '"';
                else if (c == '\\') out += '\\';
                else if (c == 'n')  out += '\n';
                else if (c == 'r')  out += '\r';
                else if (c == 't')  out += '\t';
                else out += c;
            } else {
                out += src[pos++];
            }
        }
        if (pos < src.size()) pos++; // skip closing quote
        return out;
    }

    Json parse() {
        ws();
        if (pos >= src.size()) return Json();
        char c = src[pos];

        if (c == '"') {
            return Json(parseStr());
        }
        if (c == '{') {
            Json j = Json::object();
            pos++;
            ws();
            if (pos < src.size() && src[pos] == '}') { pos++; return j; }
            while (pos < src.size()) {
                ws();
                if (pos >= src.size() || src[pos] != '"') break;
                std::string key = parseStr();
                ws();
                if (pos < src.size() && src[pos] == ':') pos++;
                ws();
                j[key] = parse();
                ws();
                if (pos < src.size() && src[pos] == ',') pos++;
                ws();
                if (pos < src.size() && src[pos] == '}') { pos++; break; }
            }
            return j;
        }
        if (c == '[') {
            Json j = Json::array();
            pos++;
            ws();
            if (pos < src.size() && src[pos] == ']') { pos++; return j; }
            while (pos < src.size()) {
                ws();
                j.push(parse());
                ws();
                if (pos < src.size() && src[pos] == ',') pos++;
                ws();
                if (pos < src.size() && src[pos] == ']') { pos++; break; }
            }
            return j;
        }
        if (c == 't') { pos += 4; return Json(true); }
        if (c == 'f') { pos += 5; return Json(false); }
        if (c == 'n') { pos += 4; return Json(); }

        size_t start = pos;
        if (c == '-') pos++;
        while (pos < src.size() && (isdigit(src[pos]) || src[pos] == '.' || src[pos] == 'e' || src[pos] == 'E' || src[pos] == '+' || src[pos] == '-'))
            pos++;
        try {
            return Json(std::stod(src.substr(start, pos - start)));
        } catch (...) {
            return Json(0.0);
        }
    }
};

static Json jsonParse(const std::string& s) {
    JsonParser p(s);
    return p.parse();
}

// ============================================================================
//  DATABASE STORAGE & DYNAMIC SETTINGS
// ============================================================================

static void writeDB(const Json& db) {
    std::ofstream f(DB_FILE);
    if (f.is_open()) {
        f << db.dump();
        f.close();
    }
}

static Json initDefaultDB() {
    Json db = Json::object();
    Json settings = Json::object();
    settings["ratePerHour"] = Json(30.0);
    Json slots = Json::array();
    for (int i = 1; i <= 12; i++) {
        char buf[8];
        snprintf(buf, sizeof(buf), "P%02d", i);
        slots.push(Json(std::string(buf)));
    }
    settings["slots"] = slots;
    db["settings"] = settings;
    db["users"]    = Json::array();
    db["vehicles"] = Json::array();
    return db;
}

static Json readDB() {
    std::ifstream f(DB_FILE);
    if (!f.is_open()) {
        Json db = initDefaultDB();
        writeDB(db);
        return db;
    }
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    f.close();
    if (content.empty()) {
        Json db = initDefaultDB();
        writeDB(db);
        return db;
    }
    try {
        Json db = jsonParse(content);
        bool modified = false;

        if (!db.has("users"))    { db["users"] = Json::array(); modified = true; }
        if (!db.has("vehicles")) { db["vehicles"] = Json::array(); modified = true; }

        if (!db.has("settings")) {
            Json settings = Json::object();
            settings["ratePerHour"] = Json(30.0);
            Json slots = Json::array();
            for (int i = 1; i <= 12; i++) {
                char buf[8];
                snprintf(buf, sizeof(buf), "P%02d", i);
                slots.push(Json(std::string(buf)));
            }
            settings["slots"] = slots;
            db["settings"] = settings;
            modified = true;
        } else {
            if (!db["settings"].has("ratePerHour") || db["settings"]["ratePerHour"].num() <= 0) {
                db["settings"]["ratePerHour"] = Json(30.0);
                modified = true;
            }
            if (!db["settings"].has("slots") || db["settings"]["slots"].arr.empty()) {
                Json slots = Json::array();
                for (int i = 1; i <= 12; i++) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "P%02d", i);
                    slots.push(Json(std::string(buf)));
                }
                db["settings"]["slots"] = slots;
                modified = true;
            }
        }

        if (modified) writeDB(db);
        return db;
    } catch (...) {
        Json db = initDefaultDB();
        writeDB(db);
        return db;
    }
}

// ── Dynamic Rate & Slot Helpers ──────────────────────────────────────────────

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, b - a + 1);
}

static double getRatePerHour(const Json& db) {
    if (db.has("settings") && db["settings"].has("ratePerHour")) {
        double r = db["settings"]["ratePerHour"].num();
        if (r > 0) return r;
    }
    return 30.0;
}

static std::vector<std::string> getAllSlots(const Json& db) {
    std::vector<std::string> slots;
    if (db.has("settings") && db["settings"].has("slots")) {
        const Json& arr = db["settings"]["slots"];
        for (size_t i = 0; i < arr.arr.size(); i++) {
            std::string s = trim(arr.arr[i].str());
            if (!s.empty()) slots.push_back(s);
        }
    }
    if (slots.empty()) {
        for (int i = 1; i <= 12; i++) {
            char buf[8];
            snprintf(buf, sizeof(buf), "P%02d", i);
            slots.push_back(std::string(buf));
        }
    }
    return slots;
}

static std::vector<std::string> getOccupiedSlots(const Json& db) {
    std::vector<std::string> slots;
    const Json& vehicles = db["vehicles"];
    for (size_t i = 0; i < vehicles.arr.size(); i++) {
        if (vehicles.arr[i]["status"].str() == "Parked")
            slots.push_back(vehicles.arr[i]["slot"].str());
    }
    return slots;
}

static std::string nextAvailableSlot(const Json& db) {
    std::vector<std::string> allSlots = getAllSlots(db);
    std::vector<std::string> occupied = getOccupiedSlots(db);
    for (const auto& slot : allSlots) {
        if (std::find(occupied.begin(), occupied.end(), slot) == occupied.end()) {
            return slot;
        }
    }
    return "";
}

static std::string urlDecode(const std::string& in) {
    std::string out;
    for (size_t i = 0; i < in.size(); i++) {
        if (in[i] == '%' && i + 2 < in.size()) {
            std::string hex = in.substr(i + 1, 2);
            char ch = (char)strtol(hex.c_str(), nullptr, 16);
            out += ch;
            i += 2;
        } else if (in[i] == '+') {
            out += ' ';
        } else {
            out += in[i];
        }
    }
    return out;
}

static std::map<std::string, std::string> parseQuery(const std::string& qs) {
    std::map<std::string, std::string> m;
    std::istringstream ss(qs);
    std::string pair;
    while (std::getline(ss, pair, '&')) {
        size_t eq = pair.find('=');
        if (eq != std::string::npos)
            m[urlDecode(pair.substr(0, eq))] = urlDecode(pair.substr(eq + 1));
    }
    return m;
}

static std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    return s;
}

static std::string nowISO() {
    time_t t = time(nullptr);
    struct tm* gmt = gmtime(&t);
    char buf[32];
    if (gmt) {
        strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", gmt);
        return std::string(buf);
    }
    return "2026-01-01T00:00:00Z";
}

static std::string makeId() {
    time_t t = time(nullptr);
    char buf[16];
    snprintf(buf, sizeof(buf), "PK%06lld", (long long)(t % 1000000));
    return std::string(buf);
}

struct FeeResult { long long hours; double fee; };

static FeeResult calcFee(double ratePerHour, const std::string& entryISO, const std::string& exitISO = "") {
    auto parseISO = [](const std::string& iso) -> time_t {
        struct tm t;
        std::memset(&t, 0, sizeof(t));
        sscanf(iso.c_str(), "%d-%d-%dT%d:%d:%d",
            &t.tm_year, &t.tm_mon, &t.tm_mday,
            &t.tm_hour, &t.tm_min, &t.tm_sec);
        t.tm_year -= 1900;
        t.tm_mon  -= 1;
        return mktime(&t);
    };
    time_t entry = parseISO(entryISO);
    time_t exitT;
    if (exitISO.empty()) {
        // Use current time as estimate for active sessions
        exitT = time(nullptr);
    } else {
        exitT = parseISO(exitISO);
    }
    double diffSec = difftime(exitT, entry);
    long long hours = (long long)std::max(1.0, std::ceil(diffSec / 3600.0));
    return { hours, hours * ratePerHour };
}

// ============================================================================
//  HTTP STRUCTURES & HELPERS
// ============================================================================

struct Request {
    std::string method;
    std::string path;
    std::string queryStr;
    std::map<std::string, std::string> query;
    std::map<std::string, std::string> headers;
    std::string body;
    Json        bodyJson;
};

static std::string statusText(int code) {
    switch (code) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 409: return "Conflict";
        case 500: return "Internal Server Error";
        case 503: return "Service Unavailable";
        default:  return "OK";
    }
}

static std::string buildHttpResponse(int code, const std::string& jsonBody) {
    std::ostringstream res;
    res << "HTTP/1.1 " << code << " " << statusText(code) << "\r\n"
        << "Content-Type: application/json; charset=utf-8\r\n"
        << "Content-Length: " << jsonBody.size() << "\r\n"
        << "Access-Control-Allow-Origin: *\r\n"
        << "Access-Control-Allow-Methods: GET, POST, DELETE, OPTIONS\r\n"
        << "Access-Control-Allow-Headers: Content-Type, x-admin-token\r\n"
        << "Connection: close\r\n"
        << "\r\n"
        << jsonBody;
    return res.str();
}

static std::string buildFileResponse(const std::string& filepath, const std::string& mime) {
    std::ifstream f(filepath, std::ios::binary);
    if (!f.is_open()) return buildHttpResponse(404, "{\"error\":\"File not found\"}");
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    f.close();
    std::ostringstream res;
    res << "HTTP/1.1 200 OK\r\n"
        << "Content-Type: " << mime << "\r\n"
        << "Content-Length: " << content.size() << "\r\n"
        << "Access-Control-Allow-Origin: *\r\n"
        << "Connection: close\r\n"
        << "\r\n";
    return res.str() + content;
}

static std::string guessMime(const std::string& path) {
    if (path.size() >= 5 && path.substr(path.size()-5) == ".html") return "text/html; charset=utf-8";
    if (path.size() >= 4 && path.substr(path.size()-4) == ".css")  return "text/css; charset=utf-8";
    if (path.size() >= 3 && path.substr(path.size()-3) == ".js")   return "application/javascript; charset=utf-8";
    if (path.size() >= 4 && path.substr(path.size()-4) == ".png")  return "image/png";
    if (path.size() >= 4 && path.substr(path.size()-4) == ".jpg")  return "image/jpeg";
    if (path.size() >= 5 && path.substr(path.size()-5) == ".jpeg") return "image/jpeg";
    if (path.size() >= 4 && path.substr(path.size()-4) == ".svg")  return "image/svg+xml";
    if (path.size() >= 4 && path.substr(path.size()-4) == ".ico")  return "image/x-icon";
    return "text/plain; charset=utf-8";
}

static std::string jsonError(const std::string& msg) {
    Json j = Json::object();
    j["error"] = Json(msg);
    return j.dump();
}

static std::string jsonOk(const std::string& msg) {
    Json j = Json::object();
    j["message"] = Json(msg);
    return j.dump();
}

static Request parseRequest(const std::string& raw) {
    Request req;
    std::istringstream stream(raw);
    std::string line;

    std::getline(stream, line);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::istringstream rl(line);
    std::string pathFull;
    rl >> req.method >> pathFull;

    size_t qpos = pathFull.find('?');
    if (qpos != std::string::npos) {
        req.path     = pathFull.substr(0, qpos);
        req.queryStr = pathFull.substr(qpos + 1);
        req.query    = parseQuery(req.queryStr);
    } else {
        req.path = pathFull;
    }

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) break;
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string key = toLower(trim(line.substr(0, colon)));
            std::string val = trim(line.substr(colon + 1));
            req.headers[key] = val;
        }
    }

    if (req.headers.count("content-length")) {
        try {
            int len = std::stoi(req.headers["content-length"]);
            if (len > 0) {
                req.body.resize(len);
                stream.read(&req.body[0], len);
                try { req.bodyJson = jsonParse(req.body); } catch (...) {}
            }
        } catch (...) {}
    }

    return req;
}

// ============================================================================
//  REGULAR USER ROUTE HANDLERS
// ============================================================================

static std::string handleRegister(const Request& req) {
    std::string name  = trim(req.bodyJson["name"].str());
    std::string email = toLower(trim(req.bodyJson["email"].str()));
    std::string phone = trim(req.bodyJson["phone"].str());
    std::string pass  = req.bodyJson["password"].str();

    if (name.empty() || email.empty() || phone.empty() || pass.empty())
        return buildHttpResponse(400, jsonError("All fields are required."));
    if (pass.size() < 6)
        return buildHttpResponse(400, jsonError("Password must be at least 6 characters."));

    Json db = readDB();
    Json& users = db["users"];
    for (size_t i = 0; i < users.arr.size(); i++) {
        if (users.arr[i]["email"].str() == email)
            return buildHttpResponse(409, jsonError("This email is already registered. Please log in."));
    }

    Json user = Json::object();
    user["name"]     = Json(name);
    user["email"]    = Json(email);
    user["phone"]    = Json(phone);
    user["password"] = Json(pass);
    users.arr.push_back(user);

    writeDB(db);
    return buildHttpResponse(201, jsonOk("Account created successfully!"));
}

// ── Forgot Password: send OTP to phone ───────────────────────────────────────
static std::string handleForgotPassword(const Request& req) {
    std::string phone = trim(req.bodyJson["phone"].str());
    if (phone.empty())
        return buildHttpResponse(400, jsonError("Phone number is required."));

    Json db = readDB();
    const Json& users = db["users"];
    bool found = false;
    std::string userName = "";
    for (size_t i = 0; i < users.arr.size(); i++) {
        if (users.arr[i]["phone"].str() == phone) {
            found = true;
            userName = users.arr[i]["name"].str();
            break;
        }
    }
    if (!found)
        return buildHttpResponse(404, jsonError("No account found with this phone number."));

    // Generate 6-digit OTP
    srand((unsigned int)(time(nullptr) ^ (uintptr_t)&phone));
    int otpInt = 100000 + rand() % 900000;
    char otpBuf[8];
    snprintf(otpBuf, sizeof(otpBuf), "%06d", otpInt);
    std::string otp(otpBuf);

    // Store OTP with 10-minute expiry
    g_otpStore[phone] = { otp, time(nullptr) + 600 };

    Json resp = Json::object();
    resp["message"] = Json("OTP sent successfully to +91" + phone);
    resp["otp"]     = Json(otp);       // returned for demo (no real SMS gateway)
    resp["name"]    = Json(userName);
    return buildHttpResponse(200, resp.dump());
}

// ── Reset Password: verify OTP and set new password ──────────────────────────
static std::string handleResetPassword(const Request& req) {
    std::string phone       = trim(req.bodyJson["phone"].str());
    std::string otp         = trim(req.bodyJson["otp"].str());
    std::string newPassword = req.bodyJson["newPassword"].str();

    if (phone.empty() || otp.empty() || newPassword.empty())
        return buildHttpResponse(400, jsonError("Phone, OTP and new password are required."));

    if (newPassword.size() < 6)
        return buildHttpResponse(400, jsonError("Password must be at least 6 characters."));

    // Check OTP
    auto it = g_otpStore.find(phone);
    if (it == g_otpStore.end())
        return buildHttpResponse(400, jsonError("No OTP requested for this number. Please request again."));

    if (time(nullptr) > it->second.second)
        return buildHttpResponse(400, jsonError("OTP has expired. Please request a new one."));

    if (it->second.first != otp)
        return buildHttpResponse(400, jsonError("Incorrect OTP. Please check and try again."));

    // OTP valid — update password
    Json db = readDB();
    Json& users = db["users"];
    bool updated = false;
    for (size_t i = 0; i < users.arr.size(); i++) {
        if (users.arr[i]["phone"].str() == phone) {
            users.arr[i]["password"] = Json(newPassword);
            updated = true;
            break;
        }
    }
    if (!updated)
        return buildHttpResponse(404, jsonError("User not found."));

    writeDB(db);
    g_otpStore.erase(it);   // invalidate OTP after use

    return buildHttpResponse(200, jsonOk("Password reset successfully! You can now log in."));
}

static std::string handleLogin(const Request& req) {
    std::string email = toLower(trim(req.bodyJson["email"].str()));
    std::string pass  = req.bodyJson["password"].str();

    if (email.empty() || pass.empty())
        return buildHttpResponse(400, jsonError("Email and password are required."));

    Json db = readDB();
    const Json& users = db["users"];
    for (size_t i = 0; i < users.arr.size(); i++) {
        const Json& u = users.arr[i];
        if (u["email"].str() == email && u["password"].str() == pass) {
            Json resp = Json::object();
            resp["message"] = Json("Login successful!");
            Json usr = Json::object();
            usr["name"]  = Json(u["name"].str());
            usr["email"] = Json(u["email"].str());
            resp["user"] = usr;
            return buildHttpResponse(200, resp.dump());
        }
    }
    return buildHttpResponse(401, jsonError("Invalid email or password. Please try again."));
}

static std::string handleSlots(const Request&) {
    Json db = readDB();
    std::vector<std::string> allSlots = getAllSlots(db);
    double rate = getRatePerHour(db);

    Json parked = Json::array();
    const Json& vehicles = db["vehicles"];
    for (size_t i = 0; i < vehicles.arr.size(); i++) {
        if (vehicles.arr[i]["status"].str() == "Parked")
            parked.push(vehicles.arr[i]);
    }
    int totalSlots = (int)allSlots.size();
    int occupied   = (int)parked.arr.size();
    int available  = std::max(0, totalSlots - occupied);

    Json resp = Json::object();
    resp["total"]          = Json(totalSlots);
    resp["available"]      = Json(available);
    resp["occupied"]       = Json(occupied);
    resp["ratePerHour"]    = Json(rate);

    Json sArr = Json::array();
    for (const auto& s : allSlots) sArr.push(Json(s));
    resp["slots"]          = sArr;
    resp["parkedVehicles"] = parked;
    return buildHttpResponse(200, resp.dump());
}

static std::string handleEnter(const Request& req) {
    std::string number     = trim(req.bodyJson["number"].str());
    std::string type       = trim(req.bodyJson["type"].str());
    std::string ownerName  = trim(req.bodyJson["ownerName"].str());
    std::string ownerEmail = toLower(trim(req.bodyJson["ownerEmail"].str()));

    std::transform(number.begin(), number.end(), number.begin(), ::toupper);

    if (number.empty() || type.empty() || ownerName.empty() || ownerEmail.empty())
        return buildHttpResponse(400, jsonError("Vehicle number, type, and owner details are required."));

    Json db = readDB();
    Json& vehicles = db["vehicles"];
    double rate = getRatePerHour(db);

    for (size_t i = 0; i < vehicles.arr.size(); i++) {
        if (vehicles.arr[i]["number"].str() == number &&
            vehicles.arr[i]["status"].str() == "Parked")
            return buildHttpResponse(409, jsonError("Vehicle " + number + " is already parked in the lot!"));
    }

    std::string slot = nextAvailableSlot(db);
    if (slot.empty())
        return buildHttpResponse(503, jsonError("Sorry, the parking lot is completely full!"));

    Json v = Json::object();
    v["id"]            = Json(makeId());
    v["number"]        = Json(number);
    v["type"]          = Json(type);
    v["owner"]         = Json(ownerName);
    v["email"]         = Json(ownerEmail);
    v["slot"]          = Json(slot);
    v["entryTime"]     = Json(nowISO());
    v["exitTime"]      = Json("");
    v["ratePerHour"]   = Json(rate);
    v["fee"]           = Json(0.0);
    v["billableHours"] = Json(0.0);
    v["status"]        = Json("Parked");

    vehicles.arr.push_back(v);
    writeDB(db);

    Json resp = Json::object();
    resp["message"] = Json("Vehicle registered! Assigned slot: " + slot);
    resp["vehicle"] = v;
    return buildHttpResponse(201, resp.dump());
}

static std::string handleSearch(const Request& req) {
    std::string plate = req.query.count("plate") ? req.query.at("plate") : "";
    std::string email = req.query.count("email") ? toLower(req.query.at("email")) : "";

    std::transform(plate.begin(), plate.end(), plate.begin(), ::toupper);

    if (plate.empty())
        return buildHttpResponse(400, jsonError("Please provide a vehicle plate number."));
    if (email.empty())
        return buildHttpResponse(401, jsonError("You must be logged in to search for a vehicle exit."));

    Json db = readDB();
    const Json& vehicles = db["vehicles"];
    double rate = getRatePerHour(db);

    for (size_t i = 0; i < vehicles.arr.size(); i++) {
        const Json& v = vehicles.arr[i];
        if (v["number"].str() == plate && v["status"].str() == "Parked") {
            std::string vEmail = toLower(v["email"].str());
            if (!vEmail.empty() && vEmail != email) {
                Json resp = Json::object();
                resp["error"]     = Json("ACCESS_DENIED");
                resp["ownerName"] = Json(v["owner"].str());
                resp["message"]   = Json("Vehicle " + plate + " is registered to a different account. Only its owner can exit this vehicle.");
                return buildHttpResponse(403, resp.dump());
            }

            FeeResult fee = calcFee(rate, v["entryTime"].str());
            Json resp = Json::object();
            resp["vehicle"]        = v;
            resp["estimatedHours"] = Json((double)fee.hours);
            resp["estimatedFee"]   = Json(fee.fee);
            resp["ratePerHour"]    = Json(rate);
            return buildHttpResponse(200, resp.dump());
        }
    }
    return buildHttpResponse(404, jsonError("No parked vehicle found with number \"" + plate + "\". Check if it has already exited or the plate is mistyped."));
}

static std::string handleExit(const Request& req, const std::string& vehicleId) {
    std::string email = toLower(trim(req.bodyJson["email"].str()));
    if (email.empty())
        return buildHttpResponse(401, jsonError("You must be logged in to exit a vehicle."));

    Json db = readDB();
    Json& vehicles = db["vehicles"];
    double rate = getRatePerHour(db);

    for (size_t i = 0; i < vehicles.arr.size(); i++) {
        Json& v = vehicles.arr[i];
        if (v["id"].str() == vehicleId && v["status"].str() == "Parked") {
            std::string vEmail = toLower(v["email"].str());
            if (!vEmail.empty() && vEmail != email) {
                return buildHttpResponse(403, jsonError(
                    "Security denied: Vehicle \"" + v["number"].str() +
                    "\" belongs to a different account. Only the owner can exit."));
            }

            std::string exitTime = nowISO();
            FeeResult fee = calcFee(rate, v["entryTime"].str(), exitTime);
            v["exitTime"]      = Json(exitTime);
            v["billableHours"] = Json((double)fee.hours);
            v["ratePerHour"]   = Json(rate);
            v["fee"]           = Json(fee.fee);
            v["status"]        = Json("Exited");
            writeDB(db);

            Json resp = Json::object();
            resp["message"] = Json("Checkout successful!");
            resp["vehicle"] = v;
            return buildHttpResponse(200, resp.dump());
        }
    }
    return buildHttpResponse(404, jsonError("Vehicle record not found or it has already exited."));
}

static std::string handleMyVehicles(const Request& req) {
    std::string email = req.query.count("email") ? toLower(req.query.at("email")) : "";
    if (email.empty())
        return buildHttpResponse(401, jsonError("Email parameter required."));

    Json db = readDB();
    const Json& vehicles = db["vehicles"];
    Json myParked = Json::array();
    for (size_t i = 0; i < vehicles.arr.size(); i++) {
        const Json& v = vehicles.arr[i];
        if (v["status"].str() == "Parked" && toLower(v["email"].str()) == email)
            myParked.push(v);
    }
    Json resp = Json::object();
    resp["vehicles"] = myParked;
    return buildHttpResponse(200, resp.dump());
}

static std::string handleReceipt(const Request&, const std::string& vehicleId) {
    Json db = readDB();
    const Json& vehicles = db["vehicles"];
    for (size_t i = 0; i < vehicles.arr.size(); i++) {
        if (vehicles.arr[i]["id"].str() == vehicleId) {
            Json resp = Json::object();
            resp["vehicle"] = vehicles.arr[i];
            return buildHttpResponse(200, resp.dump());
        }
    }
    return buildHttpResponse(404, jsonError("Receipt not found."));
}

// ============================================================================
//  ADMIN PANEL ROUTE HANDLERS
// ============================================================================

static bool isAdminRequest(const Request& req) {
    auto it = req.headers.find("x-admin-token");
    return it != req.headers.end() && it->second == std::string(ADMIN_TOKEN);
}

static std::string handleAdminLogin(const Request& req) {
    std::string user = trim(req.bodyJson["username"].str());
    std::string pass = req.bodyJson["password"].str();

    bool ok1 = (user == std::string(ADMIN_USER_1) && pass == std::string(ADMIN_PASS_1));
    bool ok2 = (user == std::string(ADMIN_USER_2) && pass == std::string(ADMIN_PASS_2));

    if (ok1 || ok2) {
        Json resp = Json::object();
        resp["message"] = Json("Admin login successful!");
        resp["token"]   = Json(std::string(ADMIN_TOKEN));
        return buildHttpResponse(200, resp.dump());
    }
    return buildHttpResponse(401, jsonError("Invalid admin credentials."));
}

static std::string handleAdminStats(const Request& req) {
    if (!isAdminRequest(req)) return buildHttpResponse(403, jsonError("Admin access required."));
    Json db = readDB();
    std::vector<std::string> allSlots = getAllSlots(db);
    double rate = getRatePerHour(db);

    int totalUsers    = (int)db["users"].arr.size();
    int totalVehicles = (int)db["vehicles"].arr.size();
    int totalSlots    = (int)allSlots.size();
    int parked = 0;
    double revenue = 0.0;
    for (size_t i = 0; i < db["vehicles"].arr.size(); i++) {
        const Json& v = db["vehicles"].arr[i];
        if (v["status"].str() == "Parked") parked++;
        revenue += v["fee"].num();
    }
    Json resp = Json::object();
    resp["totalUsers"]     = Json(totalUsers);
    resp["totalVehicles"]  = Json(totalVehicles);
    resp["parkedNow"]      = Json(parked);
    resp["totalSlots"]     = Json(totalSlots);
    resp["availableSlots"] = Json(std::max(0, totalSlots - parked));
    resp["totalRevenue"]   = Json(revenue);
    resp["ratePerHour"]    = Json(rate);
    return buildHttpResponse(200, resp.dump());
}

static std::string handleAdminGetSettings(const Request& req) {
    if (!isAdminRequest(req)) return buildHttpResponse(403, jsonError("Admin access required."));
    Json db = readDB();
    double rate = getRatePerHour(db);
    std::vector<std::string> allSlots = getAllSlots(db);
    std::vector<std::string> occupied = getOccupiedSlots(db);

    Json resp = Json::object();
    resp["ratePerHour"] = Json(rate);
    resp["totalSlots"]  = Json((int)allSlots.size());

    Json sArr = Json::array();
    for (const auto& s : allSlots) sArr.push(Json(s));
    resp["slots"] = sArr;

    Json oArr = Json::array();
    for (const auto& s : occupied) oArr.push(Json(s));
    resp["occupiedSlots"] = oArr;
    return buildHttpResponse(200, resp.dump());
}

static std::string handleAdminUpdateSettings(const Request& req) {
    if (!isAdminRequest(req)) return buildHttpResponse(403, jsonError("Admin access required."));
    if (!req.bodyJson.has("ratePerHour")) {
        return buildHttpResponse(400, jsonError("ratePerHour is required."));
    }
    double newRate = req.bodyJson["ratePerHour"].num();
    if (newRate <= 0 || newRate > 10000) {
        return buildHttpResponse(400, jsonError("Please enter a valid hourly rate between 1 and 10,000."));
    }

    Json db = readDB();
    if (!db.has("settings")) db["settings"] = Json::object();
    db["settings"]["ratePerHour"] = Json(newRate);
    writeDB(db);

    Json resp = Json::object();
    resp["message"]     = Json("Hourly parking rate updated successfully!");
    resp["ratePerHour"] = Json(newRate);
    return buildHttpResponse(200, resp.dump());
}

static std::string handleAdminAddSlot(const Request& req) {
    if (!isAdminRequest(req)) return buildHttpResponse(403, jsonError("Admin access required."));
    std::string name = trim(req.bodyJson["slotName"].str());
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);

    Json db = readDB();
    std::vector<std::string> allSlots = getAllSlots(db);

    if (name.empty()) {
        int maxP = 0;
        for (const auto& s : allSlots) {
            if (s.size() > 1 && s[0] == 'P') {
                try {
                    int num = std::stoi(s.substr(1));
                    if (num > maxP) maxP = num;
                } catch (...) {}
            }
        }
        char buf[16];
        snprintf(buf, sizeof(buf), "P%02d", maxP + 1);
        name = std::string(buf);
    } else {
        if (name.size() > 8) {
            return buildHttpResponse(400, jsonError("Slot name must be 8 characters or less."));
        }
        for (char c : name) {
            if (!isalnum((unsigned char)c) && c != '-') {
                return buildHttpResponse(400, jsonError("Slot name can only contain letters, numbers, and dashes."));
            }
        }
    }

    for (const auto& s : allSlots) {
        if (s == name) {
            return buildHttpResponse(409, jsonError("Slot " + name + " already exists!"));
        }
    }

    if (allSlots.size() >= 100) {
        return buildHttpResponse(400, jsonError("Maximum slot limit of 100 bays reached."));
    }

    allSlots.push_back(name);
    Json newArr = Json::array();
    for (const auto& s : allSlots) newArr.push(Json(s));

    if (!db.has("settings")) db["settings"] = Json::object();
    db["settings"]["slots"] = newArr;
    writeDB(db);

    Json resp = Json::object();
    resp["message"]    = Json("Slot " + name + " added successfully!");
    resp["slot"]       = Json(name);
    resp["totalSlots"] = Json((int)allSlots.size());
    resp["slots"]      = newArr;
    return buildHttpResponse(201, resp.dump());
}

static std::string handleAdminDeleteSlot(const Request& req, const std::string& rawSlotName) {
    if (!isAdminRequest(req)) return buildHttpResponse(403, jsonError("Admin access required."));
    std::string slotName = trim(rawSlotName);
    std::transform(slotName.begin(), slotName.end(), slotName.begin(), ::toupper);

    Json db = readDB();
    std::vector<std::string> allSlots = getAllSlots(db);
    auto it = std::find(allSlots.begin(), allSlots.end(), slotName);
    if (it == allSlots.end()) {
        return buildHttpResponse(404, jsonError("Slot " + slotName + " not found."));
    }

    std::vector<std::string> occupied = getOccupiedSlots(db);
    if (std::find(occupied.begin(), occupied.end(), slotName) != occupied.end()) {
        std::string plate;
        for (size_t i = 0; i < db["vehicles"].arr.size(); i++) {
            const Json& v = db["vehicles"].arr[i];
            if (v["slot"].str() == slotName && v["status"].str() == "Parked") {
                plate = v["number"].str();
                break;
            }
        }
        std::string msg = "Cannot remove slot " + slotName + "! Vehicle " +
                          (plate.empty() ? "" : plate + " ") +
                          "is currently parked in it. Please checkout the vehicle first.";
        return buildHttpResponse(400, jsonError(msg));
    }

    if (allSlots.size() <= 1) {
        return buildHttpResponse(400, jsonError("Cannot remove the last remaining parking slot."));
    }

    allSlots.erase(it);
    Json newArr = Json::array();
    for (const auto& s : allSlots) newArr.push(Json(s));

    if (!db.has("settings")) db["settings"] = Json::object();
    db["settings"]["slots"] = newArr;
    writeDB(db);

    Json resp = Json::object();
    resp["message"]    = Json("Slot " + slotName + " removed successfully!");
    resp["slot"]       = Json(slotName);
    resp["totalSlots"] = Json((int)allSlots.size());
    resp["slots"]      = newArr;
    return buildHttpResponse(200, resp.dump());
}

static std::string handleAdminGetUsers(const Request& req) {
    if (!isAdminRequest(req)) return buildHttpResponse(403, jsonError("Admin access required."));
    Json db = readDB();
    Json safeUsers = Json::array();
    for (size_t i = 0; i < db["users"].arr.size(); i++) {
        const Json& u = db["users"].arr[i];
        Json su = Json::object();
        su["name"]  = Json(u["name"].str());
        su["email"] = Json(u["email"].str());
        su["phone"] = Json(u["phone"].str());
        safeUsers.push(su);
    }
    Json resp = Json::object();
    resp["users"] = safeUsers;
    return buildHttpResponse(200, resp.dump());
}

static std::string handleAdminDeleteUser(const Request& req, const std::string& email) {
    if (!isAdminRequest(req)) return buildHttpResponse(403, jsonError("Admin access required."));
    Json db = readDB();
    Json& users = db["users"];
    size_t before = users.arr.size();
    std::vector<Json> kept;
    for (size_t i = 0; i < users.arr.size(); i++) {
        if (users.arr[i]["email"].str() != email)
            kept.push_back(users.arr[i]);
    }
    if (kept.size() == before) return buildHttpResponse(404, jsonError("User not found."));
    users.arr = kept;
    writeDB(db);
    return buildHttpResponse(200, jsonOk("User deleted successfully."));
}

static std::string handleAdminGetVehicles(const Request& req) {
    if (!isAdminRequest(req)) return buildHttpResponse(403, jsonError("Admin access required."));
    Json db = readDB();
    Json resp = Json::object();
    resp["vehicles"] = db["vehicles"];
    return buildHttpResponse(200, resp.dump());
}

static std::string handleAdminForceExit(const Request& req, const std::string& id) {
    if (!isAdminRequest(req)) return buildHttpResponse(403, jsonError("Admin access required."));
    Json db = readDB();
    Json& vehicles = db["vehicles"];
    double rate = getRatePerHour(db);

    for (size_t i = 0; i < vehicles.arr.size(); i++) {
        Json& v = vehicles.arr[i];
        if (v["id"].str() == id && v["status"].str() == "Parked") {
            std::string exitTime = nowISO();
            FeeResult fee = calcFee(rate, v["entryTime"].str(), exitTime);
            v["exitTime"]      = Json(exitTime);
            v["billableHours"] = Json((double)fee.hours);
            v["ratePerHour"]   = Json(rate);
            v["fee"]           = Json(fee.fee);
            v["status"]        = Json("Exited");
            writeDB(db);
            Json resp = Json::object();
            resp["message"] = Json("Vehicle force-exited by admin.");
            resp["vehicle"] = v;
            return buildHttpResponse(200, resp.dump());
        }
    }
    return buildHttpResponse(404, jsonError("Parked vehicle not found."));
}

static std::string handleAdminDeleteVehicle(const Request& req, const std::string& id) {
    if (!isAdminRequest(req)) return buildHttpResponse(403, jsonError("Admin access required."));
    Json db = readDB();
    Json& vehicles = db["vehicles"];
    size_t before = vehicles.arr.size();
    std::vector<Json> kept;
    for (size_t i = 0; i < vehicles.arr.size(); i++) {
        if (vehicles.arr[i]["id"].str() != id)
            kept.push_back(vehicles.arr[i]);
    }
    if (kept.size() == before) return buildHttpResponse(404, jsonError("Vehicle record not found."));
    vehicles.arr = kept;
    writeDB(db);
    return buildHttpResponse(200, jsonOk("Vehicle record deleted."));
}

// ============================================================================
//  MAIN ROUTER
// ============================================================================

static std::string handleRedirect(const std::string& location) {
    std::ostringstream res;
    res << "HTTP/1.1 302 Found\r\n"
        << "Location: " << location << "\r\n"
        << "Content-Length: 0\r\n"
        << "Connection: close\r\n"
        << "\r\n";
    return res.str();
}

static bool startsWith(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}

static std::string route(const Request& req) {
    // CORS preflight
    if (req.method == "OPTIONS") {
        return buildHttpResponse(204, "");
    }

    // ── Regular User API Routes ───────────────────────────────────────────────
    if (req.path == "/api/register" && req.method == "POST")
        return handleRegister(req);

    if (req.path == "/api/login" && req.method == "POST")
        return handleLogin(req);

    if (req.path == "/api/forgot-password" && req.method == "POST")
        return handleForgotPassword(req);

    if (req.path == "/api/reset-password" && req.method == "POST")
        return handleResetPassword(req);

    if (req.path == "/api/slots" && req.method == "GET")
        return handleSlots(req);

    if (req.path == "/api/vehicles/enter" && req.method == "POST")
        return handleEnter(req);

    if (req.path == "/api/vehicles/search" && req.method == "GET")
        return handleSearch(req);

    if (req.path == "/api/vehicles/my" && req.method == "GET")
        return handleMyVehicles(req);

    if (startsWith(req.path, "/api/vehicles/exit/") && req.method == "POST") {
        std::string id = req.path.substr(std::string("/api/vehicles/exit/").size());
        return handleExit(req, id);
    }

    if (startsWith(req.path, "/api/vehicles/receipt/") && req.method == "GET") {
        std::string id = req.path.substr(std::string("/api/vehicles/receipt/").size());
        return handleReceipt(req, id);
    }

    // ── Admin Panel API Routes ────────────────────────────────────────────────
    if (req.path == "/api/admin/login" && req.method == "POST")
        return handleAdminLogin(req);

    if (req.path == "/api/admin/stats" && req.method == "GET")
        return handleAdminStats(req);

    if (req.path == "/api/admin/settings" && req.method == "GET")
        return handleAdminGetSettings(req);

    if (req.path == "/api/admin/settings" && req.method == "POST")
        return handleAdminUpdateSettings(req);

    if (req.path == "/api/admin/slots/add" && req.method == "POST")
        return handleAdminAddSlot(req);

    if (startsWith(req.path, "/api/admin/slots/delete/") && (req.method == "POST" || req.method == "DELETE")) {
        std::string s = urlDecode(req.path.substr(std::string("/api/admin/slots/delete/").size()));
        return handleAdminDeleteSlot(req, s);
    }

    if (req.path == "/api/admin/users" && req.method == "GET")
        return handleAdminGetUsers(req);

    if (req.path == "/api/admin/vehicles" && req.method == "GET")
        return handleAdminGetVehicles(req);

    if (startsWith(req.path, "/api/admin/users/delete/") && (req.method == "POST" || req.method == "DELETE")) {
        std::string email = urlDecode(req.path.substr(std::string("/api/admin/users/delete/").size()));
        return handleAdminDeleteUser(req, email);
    }

    if (startsWith(req.path, "/api/admin/vehicles/force-exit/") && req.method == "POST") {
        std::string id = req.path.substr(std::string("/api/admin/vehicles/force-exit/").size());
        return handleAdminForceExit(req, id);
    }

    if (startsWith(req.path, "/api/admin/vehicles/delete/") && (req.method == "POST" || req.method == "DELETE")) {
        std::string id = req.path.substr(std::string("/api/admin/vehicles/delete/").size());
        return handleAdminDeleteVehicle(req, id);
    }

    // ── Static Frontend Files ─────────────────────────────────────────────────
    if (req.path == "/" || req.path.empty()) {
        return handleRedirect("/html/index.html");
    }

    std::string fsPath = std::string(FRONTEND_DIR) + req.path;
    std::replace(fsPath.begin(), fsPath.end(), '/', '\\');

    std::string mime = guessMime(req.path);
    return buildFileResponse(fsPath, mime);
}

// ============================================================================
//  WINSOCK2 SERVER LOOP
// ============================================================================

static std::string recvAll(SOCKET sock) {
    std::string data;
    char buf[4096];
    while (true) {
        int n = recv(sock, buf, sizeof(buf), 0);
        if (n <= 0) break;
        data.append(buf, n);

        size_t hend = data.find("\r\n\r\n");
        if (hend == std::string::npos) continue;

        size_t clpos = data.find("Content-Length:");
        if (clpos == std::string::npos) clpos = data.find("content-length:");
        if (clpos == std::string::npos) break;

        size_t clend = data.find("\r\n", clpos);
        try {
            int contentLen = std::stoi(trim(data.substr(clpos + 15, clend - clpos - 15)));
            int bodyStart = (int)(hend + 4);
            int bodyReceived = (int)data.size() - bodyStart;
            if (bodyReceived >= contentLen) break;
        } catch (...) {
            break;
        }
    }
    return data;
}

int main() {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "WSAStartup failed.\n";
        return 1;
    }

    SOCKET serverSock = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSock == INVALID_SOCKET) {
        std::cerr << "Cannot create socket.\n";
        WSACleanup();
        return 1;
    }

    int opt = 1;
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));

    sockaddr_in addr = {};
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSock, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "Bind failed on port " << PORT << ". Is it already in use?\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    listen(serverSock, SOMAXCONN);

    std::cout << "=================================================" << std::endl;
    std::cout << "  CTC Parking Management System — C++ Server     " << std::endl;
    std::cout << "=================================================" << std::endl;
    std::cout << "  Server running at: http://localhost:" << PORT    << std::endl;
    std::cout << "  Open User Site:    http://localhost:" << PORT    << std::endl;
    std::cout << "  Open Admin Panel:  http://localhost:" << PORT << "/html/admin.html" << std::endl;
    std::cout << "-------------------------------------------------" << std::endl;
    std::cout << "  Admin Users: 'Bishu' (or 'admin')"               << std::endl;
    std::cout << "  Press Ctrl + C to stop the server"               << std::endl;
    std::cout << "=================================================" << std::endl;

    while (true) {
        sockaddr_in clientAddr = {};
        int addrLen = sizeof(clientAddr);
        SOCKET client = accept(serverSock, (sockaddr*)&clientAddr, &addrLen);
        if (client == INVALID_SOCKET) continue;

        DWORD timeout = 4000;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeout, sizeof(timeout));

        std::string rawReq = recvAll(client);

        if (!rawReq.empty()) {
            try {
                Request req = parseRequest(rawReq);
                std::string response = route(req);

                std::cout << req.method << " " << req.path;
                if (!req.queryStr.empty()) std::cout << "?" << req.queryStr;
                std::cout << std::endl;

                send(client, response.c_str(), (int)response.size(), 0);
            } catch (const std::exception& e) {
                std::string err = buildHttpResponse(500, jsonError(std::string("Internal error: ") + e.what()));
                send(client, err.c_str(), (int)err.size(), 0);
            }
        }

        closesocket(client);
    }

    closesocket(serverSock);
    WSACleanup();
    return 0;
}
