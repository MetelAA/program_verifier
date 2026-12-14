#include <iostream>
#include <stdexcept>
#include <fstream>
#include "ResultProcessor.hpp"
#include "Z3Adapter.hpp"


int count = 0;
#define CHECK(x) do { if (!(x)) throw std::runtime_error("Check failed: " #x); ++count; } while(false)

int main() {
    std::cout << "=== Running Tests for Component #6 (Z3 Adapter & Result Processor) ===" << std::endl;

    try {
        std::cout << "\n[1] Testing ResultProcessor..." << std::endl;
        ResultProcessor rp;

        {
            std::vector<VCResult> results = 
            {
                {"vc1", z3::unsat, ""},
                {"vc2", z3::unsat, ""}
            };
            auto report = rp.process("test_proved", results);
            CHECK(report.overall_verdict == Verdict::Proved);
            CHECK(report.has_counterexamples == false);
            std::cout << "  -> Proved test passed." << std::endl;
        }

        {
            std::vector<VCResult> results = 
            {
                {"vc1", z3::unsat, ""},
                {"vc2", z3::sat, "  Counterexample: x = 5\n"}
            };
            auto report = rp.process("test_failed", results);
            CHECK(report.overall_verdict == Verdict::Failed);
            CHECK(report.has_counterexamples == true);
            
            std::ifstream f("counterexamples_test_failed.txt");
            CHECK(f.good());
            std::cout << "  -> Failed test passed (and TXT file created)." << std::endl;
        }

        {
            std::vector<VCResult> results = 
            {
                {"vc1", z3::unknown, ""}
            };
            auto report = rp.process("test_unknown", results);
            CHECK(report.overall_verdict == Verdict::Unknown);
            std::cout << "  -> Unknown test passed." << std::endl;
        }

        std::cout << "\n[2] Testing Z3Adapter..." << std::endl;
        z3::context ctx;
        Z3Adapter adapter(ctx);

        {
            z3::expr x = ctx.int_const("x");
            z3::expr vc = (x + 0 == x); 
            auto results = adapter.verify({{"vc_valid", vc}});
            CHECK(results[0].status == z3::unsat); 
            std::cout << "  -> Z3 UNSAT (Proved) test passed." << std::endl;
        }

        {
            z3::expr x = ctx.int_const("x");
            z3::expr vc = (x > 0); 
            auto results = adapter.verify({{"vc_invalid", vc}});
            CHECK(results[0].status == z3::sat); 
            CHECK(!results[0].counterexample.empty()); 
            std::cout << "  -> Z3 SAT (Failed) test passed. Model found:\n" 
                      << results[0].counterexample << std::endl;
        }

        std::cout << "\n========================================\n";
        std::cout << count << " checks passed successfully!\n";
        std::cout << "========================================\n";

    } 
    catch (const std::exception& e) 
    {
        std::cerr << "\nTEST FAILED: " << e.what() << "\n";
        return 1;
    }

    return 0;
}