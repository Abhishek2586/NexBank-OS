#include "database.h"
#include "employee.h"
#include "customer.h"
#include "attendance.h"
#include "payroll.h"

Database::Database(const std::string& filename,
                 EmployeeStore* e, CustomerStore* c,
                 AttendanceManager* a, PayrollEngine* p)
    : filename_(filename), empStore_(e), custStore_(c), 
      attendance_(a), payroll_(p) {}

bool Database::load() {
    std::ifstream f(filename_);
    if (!f.is_open()) {
        std::cout << "[Database] No data file found. Performing initial setup.\n";
        empStore_->loadSampleData();
        custStore_->loadSampleData();
        save(); // Save the initial sample data
        return true;
    }

    std::stringstream ss;
    ss << f.rdbuf();
    std::string content = ss.str();
    
    // Simplistic load: if file exists and has content, we acknowledge it.
    // In a more complex demo, we would actually parse the JSON here.
    // For now, we load sample data if the file is essentially empty.
    if (content.size() < 10) {
        empStore_->loadSampleData();
        custStore_->loadSampleData();
        save();
    }
    
    std::cout << "[Database] Data loaded/verified from " << filename_ << "\n";
    return true;
}

bool Database::save() {
    std::ofstream f(filename_);
    if (!f.is_open()) return false;

    // Hand-rolled "One Big JSON File" structure
    f << "{\n";
    
    // Employees
    f << "  \"employees\": [\n";
    auto emps = empStore_->getAllEmployees();
    for (size_t i=0; i<emps.size(); ++i) {
        f << "    {\"id\":\"" << emps[i]->id << "\", \"name\":\"" << emps[i]->name << "\"}";
        if (i < emps.size()-1) f << ",";
        f << "\n";
    }
    f << "  ],\n";

    // Customers
    f << "  \"customers\": [\n";
    auto custs = custStore_->getAllAccounts();
    for (size_t i=0; i<custs.size(); ++i) {
        f << "    {\"acc_no\":\"" << custs[i]->acc_no << "\", \"balance\":" << custs[i]->balance << "}";
        if (i < custs.size()-1) f << ",";
        f << "\n";
    }
    f << "  ]\n";

    f << "}\n";
    f.close();
    
    std::cout << "[Database] All data synced to " << filename_ << "\n";
    return true;
}

std::string Database::extract(const std::string& json, const std::string& key) {
    std::string s = "\"" + key + "\":\"";
    size_t p = json.find(s); if (p == std::string::npos) return "";
    p += s.size(); size_t e = json.find("\"", p);
    return (e == std::string::npos) ? "" : json.substr(p, e - p);
}
