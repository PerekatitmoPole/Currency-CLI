#include <iostream>
#include <chrono>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cpr/cpr.h>

[[noreturn]] void fail (int code, const std::string& message) {
    std::cerr << message << '\n';
    std::exit(code);
}

std::string two(unsigned x) {
    std::string s = std::to_string(x);
    if (s.size() == 1) s.insert(s.begin(), '0');
    return s;
}

std::string to_string_date(std::chrono::sys_days d) {
    std::chrono::year_month_day ymd{d};
    unsigned dd = static_cast<unsigned>(ymd.day());
    unsigned mm = static_cast<unsigned>(ymd.month());
    int yyyy = int(ymd.year());
    return two(dd) + "/" + two(mm) + "/" + std::to_string(yyyy);
}

std::string& trim(std::string& s) {
    auto is_space = [](unsigned char ch){ return std::isspace(ch) != 0; };
    while (!s.empty() && is_space(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
    while (!s.empty() && is_space(static_cast<unsigned char>(s.back()))) s.pop_back();
    return s;
}

std::string to_upper_ascii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

bool extract_tag_value(const std::string& block, const std::string& tag, std::string& out) {
    const std::string open = "<" + tag + ">";
    const std::string close = "</" + tag + ">";
    size_t p1 = block.find(open);
    if (p1 == std::string::npos) return false;
    p1 += open.size();
    size_t p2 = block.find(close, p1);
    if (p2 == std::string::npos) return false;
    out = block.substr(p1, p2 - p1);
    return true;
}

std::chrono::sys_days to_days(std::string date) {
    if (date.size() != 10) fail(4, "Date must be DD.MM.YYYY or DD/MM/YYYY, got: " + date);

    if (!((date[2] == '.' && date[5] == '.') || (date[2] == '/' && date[5] == '/'))) {
        fail(4, "Date must be DD.MM.YYYY or DD/MM/YYYY, got: " + date);
    }

    auto isd = [](char c){ return std::isdigit(static_cast<unsigned char>(c)) != 0; };
    if (!isd(date[0]) || !isd(date[1]) || !isd(date[3]) || !isd(date[4]) ||
        !isd(date[6]) || !isd(date[7]) || !isd(date[8]) || !isd(date[9])) {
        fail(4, "Date must be DD.MM.YYYY or DD/MM/YYYY, got: " + date);
    }

    unsigned dd = static_cast<unsigned>(std::stoi(date.substr(0, 2)));
    unsigned mm = static_cast<unsigned>(std::stoi(date.substr(3, 2)));
    int yyyy = std::stoi(date.substr(6,4));

    std::chrono::year_month_day ymd{std::chrono::year{yyyy}, std::chrono::month{mm}, std::chrono::day{dd}};
    if (!ymd.ok()) fail(4, "Non-existent date: " + date);
    return std::chrono::sys_days{ymd};
}

std::string get_CBR_to_day(std::chrono::sys_days date) {
    const std::string url = "http://www.cbr.ru/scripts/XML_daily.asp?date_req=" + to_string_date(date);

    cpr::Response response = cpr::Get(cpr::Url{url}, cpr::Timeout{10'000});

    if (response.error.code != cpr::ErrorCode::OK) {
        fail(-1, response.error.message);
    }
    if (response.status_code != 200) {
        std::ostringstream oss;
        oss << "CBR API returned HTTP " << response.status_code << ". URL: " << url;
        if (!response.text.empty()) {
            oss << "\nResponse (first 300 chars): " << response.text.substr(0, 300);
        }
        fail(3, oss.str());
    }
    if (response.text.empty()) {
        fail(3, "CBR API returned empty body");
    }

    return response.text;
}

std::vector<std::string> get_CBR_time_period(std::chrono::sys_days from, std::chrono::sys_days to) {
    std::vector<std::string> result;
    while (from <= to) {
        result.push_back(get_CBR_to_day(from));
        ++from;
    }
    return result;
}

struct Options {
    std::string file;
    std::string vname;
    double vnom = 1.0;
    std::chrono::sys_days from{};
    std::chrono::sys_days to{};
    bool single = false;
    bool range = false;
    bool list = false;
};

Options parseOptions(int argc, char* argv[]) {
    Options opt;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];

        if (arg == "--help" || arg == "-h") {
            std::ostringstream oss;
            oss
                << "Usage:\n"
                << "  --List                List all supported currency CharCode (for date if provided)\n"
                << "  --Vname=USD           Currency code (CharCode from CBR)\n"
                << "  --Vnom=100            Amount of currency units to convert (default 1)\n"
                << "  --Date=DD.MM.YYYY     Single date\n"
                << "  --DateDate=DD.MM.YYYY-DD.MM.YYYY   Date range (inclusive)\n"
                << "  --FileName=out.txt    Optional output file (append)\n";
            fail(0, oss.str());
        }

        if (arg == "--List") {
            opt.list = true;
        } else if (arg.rfind("--Vname=", 0) == 0) {
            opt.vname = arg.substr(8);
            trim(opt.vname);
            opt.vname = to_upper_ascii(opt.vname);
        } else if (arg.rfind("--Vnom=", 0) == 0) {
            opt.vnom = std::stod(arg.substr(7));
            if (!(opt.vnom > 0.0)) fail(4, "Vnom must be > 0");
        } else if (arg.rfind("--DateDate=", 0) == 0) {
            std::string s = arg.substr(11);
            size_t dash = s.find('-');
            if (dash == std::string::npos) fail(4, "DateDate must be like DD.MM.YYYY-DD.MM.YYYY, got: " + s);

            std::string left = s.substr(0, dash);
            std::string right = s.substr(dash + 1);

            opt.from = to_days(left);
            opt.to = to_days(right);

            auto today = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now());
            if (opt.from > opt.to) fail(5, "Incorrect range to request");
            if (opt.from > today || opt.to > today) fail(5, "Dates must not be in the future");

            opt.range = true;
            opt.single = false;
        } else if (arg.rfind("--Date=", 0) == 0) {
            opt.from = to_days(arg.substr(7));
            opt.to = opt.from;
            opt.single = true;
            opt.range = false;
        } else if (arg.rfind("--FileName=", 0) == 0) {
            opt.file = arg.substr(11);
            trim(opt.file);
        } else {
            fail(4, "Unknown argument: " + arg);
        }
    }

    if (opt.list && !opt.single && !opt.range) {
        opt.from = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now());
        opt.to = opt.from;
        opt.single = true;
        opt.range = false;
    }

    if (!opt.list) {
        if (opt.vname.empty()) fail(4, "Missing --Vname= (example: --Vname=USD)");
        if (!opt.single && !opt.range) fail(4, "Missing date: use --Date=... or --DateDate=...");
    } else {
        if (!opt.single && !opt.range) fail(4, "Internal error: date mode not set for --List");
    }

    return opt;
}

void list_codes_for_xml(const std::string& xml, std::vector<std::string>& outCodes) {
    size_t pos = 0;
    while (true) {
        size_t v1 = xml.find("<Valute", pos);
        if (v1 == std::string::npos) break;
        size_t v2 = xml.find("</Valute>", v1);
        if (v2 == std::string::npos) break;

        std::string block = xml.substr(v1, (v2 - v1) + std::string("</Valute>").size());

        std::string charCode;
        if (extract_tag_value(block, "CharCode", charCode)) {
            trim(charCode);
            charCode = to_upper_ascii(charCode);
            if (!charCode.empty()) outCodes.push_back(charCode);
        }

        pos = v2 + 1;
    }
}

void result(Options *opt) {
    std::vector<std::string> xmls;
    if (opt->single) {
        xmls.push_back(get_CBR_to_day(opt->from));
    } else {
        xmls = get_CBR_time_period(opt->from, opt->to);
    }

    std::ostream* out = &std::cout;
    std::ofstream fout;
    if (!opt->file.empty()) {
        fout.open(opt->file, std::ios::app);
        if (!fout.is_open()) fail(6, "Error opening file: " + opt->file);
        out = &fout;
    }

    if (opt->list) {
        std::chrono::sys_days day = opt->from;

        for (size_t idx = 0; idx < xmls.size(); ++idx, ++day) {
            std::vector<std::string> codes;
            list_codes_for_xml(xmls[idx], codes);

            std::sort(codes.begin(), codes.end());
            codes.erase(std::unique(codes.begin(), codes.end()), codes.end());

            (*out) << "Date " << to_string_date(day) << ":\n";
            for (const auto& c : codes) {
                (*out) << c << '\n';
            }
            (*out) << '\n';
        }
        return;
    }

    std::chrono::sys_days day = opt->from;

    for (size_t idx = 0; idx < xmls.size(); ++idx, ++day) {
        const std::string& xml = xmls[idx];

        bool found = false;
        size_t pos = 0;

        while (true) {
            size_t v1 = xml.find("<Valute", pos);
            if (v1 == std::string::npos) break;
            size_t v2 = xml.find("</Valute>", v1);
            if (v2 == std::string::npos) break;

            std::string block = xml.substr(v1, (v2 - v1) + std::string("</Valute>").size());

            std::string charCode;
            if (extract_tag_value(block, "CharCode", charCode)) {
                trim(charCode);
                charCode = to_upper_ascii(charCode);

                if (charCode == opt->vname) {
                    std::string nominalStr, valueStr;
                    if (!extract_tag_value(block, "Nominal", nominalStr)) fail(7, "Nominal not found for " + opt->vname);
                    if (!extract_tag_value(block, "Value", valueStr)) fail(7, "Value not found for " + opt->vname);

                    trim(nominalStr);
                    int nominal = std::stoi(nominalStr);
                    if (nominal <= 0) fail(7, "Bad Nominal for " + opt->vname);

                    trim(valueStr);
                    for (char& c : valueStr) if (c == ',') c = '.';
                    double valueRubForNominal = std::stod(valueStr);

                    double amountRub = opt->vnom * (valueRubForNominal / static_cast<double>(nominal));

                    (*out) << charCode << ' '
                           << opt->vnom << ' '
                           << to_string_date(day) << ' '
                           << std::fixed << std::setprecision(6) << amountRub
                           << '\n';

                    found = true;
                    break;
                }
            }

            pos = v2 + 1;
        }

        if (!found) {
            fail(7, "Currency not found in XML: " + opt->vname + " for date " + to_string_date(day));
        }
    }
}

int main(int argc, char *argv[]) {
    Options opt = parseOptions(argc, argv);
    result(&opt);
    return 0;
}