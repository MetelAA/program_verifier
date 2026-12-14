#include "ResultProcessor.hpp"

FinalAnalysisReport ResultProcessor::process(const std::string& function_name, const std::vector<VCResult>& results) 
{
    FinalAnalysisReport report;
    report.function_name = function_name;
    report.vc_results = results;
    report.has_counterexamples = false;
    
    bool has_unknown = false;
    bool has_failed = false;

    for (const auto& res : results) 
    {
        if (res.status == z3::sat) 
        {
            has_failed = true;
            report.has_counterexamples = true;
        } 
        else if (res.status == z3::unknown) 
        {
            has_unknown = true;
        }
    }

    if (has_failed) 
    {
        report.overall_verdict = Verdict::Failed;
    } 
    else if (has_unknown) 
    {
        report.overall_verdict = Verdict::Unknown;
    } 
    else 
    {
        report.overall_verdict = Verdict::Proved;
    }

    print_to_console(report);

    if (report.has_counterexamples) 
    {
        save_to_txt(report);
    }

    return report;
}

void ResultProcessor::print_to_console(const FinalAnalysisReport& report) 
{
    std::cout << "========================================\n";
    std::cout << "Function: " << report.function_name << "\n";
    std::cout << "Verdict:  ";
    
    switch (report.overall_verdict) 
    {
        case Verdict::Proved:  std::cout << "PROVED\n"; break;
        case Verdict::Failed:  std::cout << "FAILED\n"; break;
        case Verdict::Unknown: std::cout << "UNKNOWN\n"; break;
    }

    std::cout << "\nVC details:\n";
    for (const auto& res : report.vc_results) 
    {
        std::cout << "  [" << res.vc_name << "] ";
        if (res.status == z3::sat) 
        {
            std::cout << "SAT (counterexample found)\n";
            std::cout << res.counterexample;
        } else if (res.status == z3::unsat) 
        {
            std::cout << "UNSAT (valid)\n";
        } 
        else 
        {
            std::cout << "UNKNOWN\n";
        }
    }
    std::cout << "========================================\n";
}

void ResultProcessor::save_to_txt(const FinalAnalysisReport& report) 
{
    std::string filename = "counterexamples_" + report.function_name + ".txt";
    std::ofstream out(filename);
    
    if (!out.is_open()) 
    {
        std::cerr << "Error: Cannot open file for writing: " << filename << "\n";
        return;
    }

    out << "========================================\n";
    out << "Function: " << report.function_name << "\n";
    out << "Verdict:  ";
    
    switch (report.overall_verdict) 
    {
        case Verdict::Proved:  out << "PROVED\n"; break;
        case Verdict::Failed:  out << "FAILED\n"; break;
        case Verdict::Unknown: out << "UNKNOWN\n"; break;
    }

    out << "\nVC details:\n";
    for (const auto& res : report.vc_results) 
    {
        out << "  [" << res.vc_name << "] ";
        if (res.status == z3::sat) 
        {
            out << "SAT (counterexample found)\n";
            out << res.counterexample << "\n";
        } 
        else if (res.status == z3::unsat) 
        {
            out << "UNSAT (valid)\n";
        } 
        else
        {
            out << "UNKNOWN\n";
        }
    }
    out << "========================================\n";
    
    out.close();
    std::cout << "\nCounterexamples saved to: " << filename << "\n";
}