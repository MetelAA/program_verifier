#include "Z3Adapter.hpp"
#include <sstream>

std::vector<VCResult> Z3Adapter::verify(const std::vector<std::pair<std::string, z3::expr>>& vcs) 
{
    std::vector<VCResult> results;
    
    for (const auto& [name, vc] : vcs) 
    {
        z3::solver solver(ctx_);
        solver.set("timeout", 15000u);
        
        solver.add(!vc); 

        z3::check_result res = solver.check();
        VCResult r;
        r.vc_name = name;
        r.status = res;
        
        if (res == z3::sat) 
        {
            z3::model m = solver.get_model();
            r.counterexample = extract_model(m);
        }
        
        results.push_back(std::move(r));
    }
    
    return results;
}

std::string Z3Adapter::extract_model(z3::model& m) 
{
    Z3_string str = Z3_model_to_string(m.ctx(), m);
    if (str) {
        return std::string("  Counterexample model:\n") + str + "\n";
    }
    return "  (empty model)\n";
}