#include <hollow/sdk/html.hpp>

#include <format>
#include <string_view>

namespace hollow {
namespace {

void append_text(std::string& html, std::string_view text) {
    for (char ch : text) {
        switch (ch) {
        case '&': html += "&amp;"; break;
        case '<': html += "&lt;"; break;
        case '>': html += "&gt;"; break;
        default: html += ch;
        }
    }
}

}

std::expected<std::string, std::string> export_html(const report_t& report) {
    std::string html = R"(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Hollow | Test report</title>
<style>
body{margin:0;background:#0C0E12;color:#E7E9EF;font:16px/1.5 Inter,system-ui,sans-serif}
main{max-width:68rem;margin:auto;padding:clamp(1rem,5vw,4rem)}
header{color:#AC88ED;font-weight:700;letter-spacing:.12em}
h1{margin:.25rem 0 2rem}h2{font-size:1rem;color:#8B91A0;margin-top:2rem}
table{width:100%;border-collapse:collapse;table-layout:fixed}
th,td{text-align:left;vertical-align:top;padding:.75rem;border-bottom:1px solid #282C34}
th{background:#15181F}th:first-child{width:50%}th:last-child{width:16%}
td,p{font:14px/1.6 "JetBrains Mono",monospace;white-space:pre-wrap;overflow-wrap:anywhere}
strong{color:#AC88ED;font-size:1.25rem}
@media print{body,header,h2,strong{color:black;background:white}th{background:white}}
</style>
</head>
<body><main><header>HOLLOW</header><h1>Test report</h1>
<h2>Line coverage</h2>
)";

    if (report.coverage) {
        const auto [covered, total] = *report.coverage;
        if (covered > total)
            return std::unexpected("Covered line count exceeds total line count");

        if (total == 0)
            html += "<p>No instrumented lines</p>";
        else
            html += std::format("<p><strong>{:.2f}%</strong> · {} of {} lines</p>",
                                100.0 * covered / total, covered, total);
    } else {
        html += "<p>Coverage unavailable</p>";
    }

    html += std::format("<h2>Diagnostics ({})</h2>", report.diagnostics.size());
    if (!report.diagnostics.empty()) {
        html += "<table><thead><tr><th>Message</th><th>File</th><th>Line</th></tr></thead><tbody>";
        for (const auto& diagnostic : report.diagnostics) {
            html += "<tr><td>";
            append_text(html, diagnostic.message);
            html += "</td><td>";
            if (diagnostic.file)
                append_text(html, *diagnostic.file);
            else
                html += "&mdash;";
            html += "</td><td>";
            html += diagnostic.line ? std::to_string(*diagnostic.line) : "&mdash;";
            html += "</td></tr>";
        }
        html += "</tbody></table>";
    }

    html += "</main></body></html>\n";
    return html;
}

}
