#pragma once
#include "VerificationTypes.hpp"
#include <string>
#include <vector>
#include <iostream>
#include <fstream>

class ResultProcessor 
{
public:
    FinalAnalysisReport process(const std::string& function_name, const std::vector<VCResult>& results);

private:
    void print_to_console(const FinalAnalysisReport& report);
    void save_to_txt(const FinalAnalysisReport& report);
};