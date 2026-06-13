/*
 * ============================================================
 *         BANK MANAGEMENT APPLICATION - C++
 *   Features: Deposit, Withdrawal, Balance Check,
 *             Account Creation, Mini Statement
 *   Storage : File-based persistent records (binary)
 * ============================================================
 */

#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <string>
#include <vector>
#include <ctime>
#include <algorithm>
#include <limits>
#include <cstring>

using namespace std;

// ─────────────────────────────────────────
//  Constants
// ─────────────────────────────────────────
const string ACCOUNTS_FILE  = "accounts.dat";
const string TXNS_FILE      = "transactions.dat";
const int    MAX_TXNS       = 10;   // mini-statement depth

// ─────────────────────────────────────────
//  Utility helpers
// ─────────────────────────────────────────
string currentTimestamp() {
    time_t now = time(nullptr);
    char buf[20];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&now));
    return string(buf);
}

void clearScreen() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void pause() {
    cout << "\n  Press Enter to continue...";
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    cin.get();
}

// ─────────────────────────────────────────
//  Transaction record
// ─────────────────────────────────────────
struct Transaction {
    char   accNo[12];
    char   type[12];      // "DEPOSIT" | "WITHDRAW" | "OPEN"
    double amount;
    double balAfter;
    char   timestamp[20];
};

// ─────────────────────────────────────────
//  Account class (fixed-size for binary I/O)
// ─────────────────────────────────────────
class Account {
public:
    char   accNo[12];
    char   holderName[50];
    char   accountType[10];   // "SAVINGS" | "CURRENT"
    double balance;
    char   pin[6];            // hashed as simple XOR string (demo)
    char   phone[12];
    char   createdAt[20];

    // ── Constructors ──────────────────────
    Account() {
        memset(this, 0, sizeof(*this));
    }

    Account(const string& no, const string& name,
            const string& type, double bal,
            const string& pinRaw, const string& ph) {
        memset(this, 0, sizeof(*this));
        strncpy(accNo,       no.c_str(),   11);
        strncpy(holderName,  name.c_str(), 49);
        strncpy(accountType, type.c_str(),  9);
        balance = bal;
        strncpy(pin,   encodePin(pinRaw).c_str(), 5);
        strncpy(phone, ph.c_str(), 11);
        strncpy(createdAt, currentTimestamp().c_str(), 19);
    }

    // ── Simple PIN obfuscation (XOR with 0x5A) ──
    static string encodePin(const string& raw) {
        string enc = raw;
        for (char& c : enc) c ^= 0x5A;
        return enc;
    }

    bool verifyPin(const string& raw) const {
        return encodePin(raw) == string(pin);
    }

    void display() const {
        cout << "\n  ┌─────────────────────────────────────┐\n";
        cout << "  │          ACCOUNT DETAILS             │\n";
        cout << "  ├─────────────────────────────────────┤\n";
        cout << "  │ Account No   : " << left << setw(21) << accNo      << "│\n";
        cout << "  │ Holder Name  : " << left << setw(21) << holderName  << "│\n";
        cout << "  │ Account Type : " << left << setw(21) << accountType << "│\n";
        cout << "  │ Phone        : " << left << setw(21) << phone        << "│\n";
        cout << "  │ Created At   : " << left << setw(21) << createdAt    << "│\n";
        cout << "  │ Balance      : Rs." << left << setw(18)
             << fixed << setprecision(2) << balance << "│\n";
        cout << "  └─────────────────────────────────────┘\n";
    }
};

// ─────────────────────────────────────────
//  FileManager – all disk I/O
// ─────────────────────────────────────────
class FileManager {
public:
    // ── Accounts ──────────────────────────
    static vector<Account> loadAccounts() {
        vector<Account> list;
        ifstream fin(ACCOUNTS_FILE, ios::binary);
        if (!fin) return list;
        Account a;
        while (fin.read(reinterpret_cast<char*>(&a), sizeof(Account)))
            list.push_back(a);
        return list;
    }

    static void saveAccounts(const vector<Account>& list) {
        ofstream fout(ACCOUNTS_FILE, ios::binary | ios::trunc);
        for (const auto& a : list)
            fout.write(reinterpret_cast<const char*>(&a), sizeof(Account));
    }

    static bool accountExists(const string& no) {
        auto list = loadAccounts();
        for (auto& a : list)
            if (string(a.accNo) == no) return true;
        return false;
    }

    static bool getAccount(const string& no, Account& out) {
        auto list = loadAccounts();
        for (auto& a : list) {
            if (string(a.accNo) == no) { out = a; return true; }
        }
        return false;
    }

    static bool updateAccount(const Account& updated) {
        auto list = loadAccounts();
        for (auto& a : list) {
            if (string(a.accNo) == string(updated.accNo)) {
                a = updated;
                saveAccounts(list);
                return true;
            }
        }
        return false;
    }

    static string generateAccNo() {
        // Format: ACC + 7-digit timestamp suffix
        time_t t = time(nullptr);
        ostringstream oss;
        oss << "ACC" << (t % 9999999 + 1000000);
        string candidate = oss.str();
        // ensure uniqueness
        while (accountExists(candidate)) {
            candidate[9]++;
        }
        return candidate;
    }

    // ── Transactions ──────────────────────
    static void appendTransaction(const Transaction& tx) {
        ofstream fout(TXNS_FILE, ios::binary | ios::app);
        fout.write(reinterpret_cast<const char*>(&tx), sizeof(Transaction));
    }

    static vector<Transaction> getTransactions(const string& no) {
        vector<Transaction> all, filtered;
        ifstream fin(TXNS_FILE, ios::binary);
        if (!fin) return filtered;
        Transaction tx;
        while (fin.read(reinterpret_cast<char*>(&tx), sizeof(Transaction)))
            all.push_back(tx);
        for (auto& t : all)
            if (string(t.accNo) == no) filtered.push_back(t);
        // return last MAX_TXNS
        if ((int)filtered.size() > MAX_TXNS)
            filtered.erase(filtered.begin(),
                           filtered.begin() + (filtered.size() - MAX_TXNS));
        return filtered;
    }
};

// ─────────────────────────────────────────
//  BankSystem – business logic
// ─────────────────────────────────────────
class BankSystem {
public:
    // ── Create account ────────────────────
    static void createAccount() {
        clearScreen();
        cout << "\n  ══════════  OPEN NEW ACCOUNT  ══════════\n";

        string name, type, pinRaw, phone;
        double initDep;

        cout << "  Full Name       : "; cin.ignore(); getline(cin, name);
        if (name.empty()) { cout << "  [!] Name cannot be empty.\n"; pause(); return; }

        cout << "  Account Type\n  1. SAVINGS  2. CURRENT\n  Choice : ";
        int ch; cin >> ch;
        type = (ch == 2) ? "CURRENT" : "SAVINGS";

        cout << "  Phone Number    : "; cin >> phone;
        cout << "  Initial Deposit : Rs."; cin >> initDep;
        if (initDep < 500) {
            cout << "  [!] Minimum initial deposit is Rs.500.\n";
            pause(); return;
        }

        cout << "  Set 4-digit PIN : "; cin >> pinRaw;
        if (pinRaw.size() != 4 || pinRaw.find_first_not_of("0123456789") != string::npos) {
            cout << "  [!] PIN must be exactly 4 digits.\n"; pause(); return;
        }

        string accNo = FileManager::generateAccNo();
        Account acc(accNo, name, type, initDep, pinRaw, phone);

        auto list = FileManager::loadAccounts();
        list.push_back(acc);
        FileManager::saveAccounts(list);

        // Record opening transaction
        Transaction tx;
        strncpy(tx.accNo,    accNo.c_str(), 11);
        strncpy(tx.type,     "OPEN",        11);
        tx.amount    = initDep;
        tx.balAfter  = initDep;
        strncpy(tx.timestamp, currentTimestamp().c_str(), 19);
        FileManager::appendTransaction(tx);

        cout << "\n  ✔  Account created successfully!\n";
        cout << "  ➤  Your Account Number : " << accNo << "\n";
        acc.display();
        pause();
    }

    // ── Authenticate ──────────────────────
    static bool authenticate(const string& no, Account& acc) {
        if (!FileManager::getAccount(no, acc)) {
            cout << "  [!] Account not found.\n"; return false;
        }
        cout << "  Enter PIN : ";
        string pin; cin >> pin;
        if (!acc.verifyPin(pin)) {
            cout << "  [!] Incorrect PIN.\n"; return false;
        }
        return true;
    }

    // ── Deposit ───────────────────────────
    static void deposit() {
        clearScreen();
        cout << "\n  ══════════════  DEPOSIT  ══════════════\n";
        string no;
        cout << "  Account Number : "; cin >> no;
        Account acc;
        if (!authenticate(no, acc)) { pause(); return; }

        double amt;
        cout << "  Amount to Deposit : Rs."; cin >> amt;
        if (amt <= 0) { cout << "  [!] Invalid amount.\n"; pause(); return; }

        acc.balance += amt;
        FileManager::updateAccount(acc);

        Transaction tx;
        strncpy(tx.accNo,    no.c_str(),   11);
        strncpy(tx.type,     "DEPOSIT",    11);
        tx.amount   = amt;
        tx.balAfter = acc.balance;
        strncpy(tx.timestamp, currentTimestamp().c_str(), 19);
        FileManager::appendTransaction(tx);

        cout << "\n  ✔  Deposit successful!\n";
        cout << "  ➤  New Balance : Rs." << fixed << setprecision(2) << acc.balance << "\n";
        pause();
    }

    // ── Withdraw ──────────────────────────
    static void withdraw() {
        clearScreen();
        cout << "\n  ════════════  WITHDRAWAL  ════════════\n";
        string no;
        cout << "  Account Number : "; cin >> no;
        Account acc;
        if (!authenticate(no, acc)) { pause(); return; }

        double amt;
        cout << "  Amount to Withdraw : Rs."; cin >> amt;
        if (amt <= 0) { cout << "  [!] Invalid amount.\n"; pause(); return; }

        double minBalance = (string(acc.accountType) == "SAVINGS") ? 500.0 : 1000.0;
        if (acc.balance - amt < minBalance) {
            cout << "  [!] Insufficient funds. Minimum balance Rs."
                 << minBalance << " must be maintained.\n";
            pause(); return;
        }

        acc.balance -= amt;
        FileManager::updateAccount(acc);

        Transaction tx;
        strncpy(tx.accNo,    no.c_str(),   11);
        strncpy(tx.type,     "WITHDRAW",   11);
        tx.amount   = amt;
        tx.balAfter = acc.balance;
        strncpy(tx.timestamp, currentTimestamp().c_str(), 19);
        FileManager::appendTransaction(tx);

        cout << "\n  ✔  Withdrawal successful!\n";
        cout << "  ➤  Remaining Balance : Rs." << fixed << setprecision(2) << acc.balance << "\n";
        pause();
    }

    // ── Balance Inquiry ───────────────────
    static void balanceInquiry() {
        clearScreen();
        cout << "\n  ════════  BALANCE INQUIRY  ════════\n";
        string no;
        cout << "  Account Number : "; cin >> no;
        Account acc;
        if (!authenticate(no, acc)) { pause(); return; }
        acc.display();
        pause();
    }

    // ── Mini Statement ────────────────────
    static void miniStatement() {
        clearScreen();
        cout << "\n  ════════  MINI STATEMENT  ════════\n";
        string no;
        cout << "  Account Number : "; cin >> no;
        Account acc;
        if (!authenticate(no, acc)) { pause(); return; }

        auto txns = FileManager::getTransactions(no);
        if (txns.empty()) {
            cout << "  No transactions found.\n"; pause(); return;
        }

        cout << "\n  Account  : " << no << "  (" << acc.holderName << ")\n";
        cout << "  ─────────────────────────────────────────────────────\n";
        cout << left
             << setw(20) << "  Timestamp"
             << setw(12) << "Type"
             << setw(14) << "Amount(Rs.)"
             << setw(14) << "Balance(Rs.)" << "\n";
        cout << "  ─────────────────────────────────────────────────────\n";
        for (auto& t : txns) {
            cout << "  " << left
                 << setw(20) << t.timestamp
                 << setw(12) << t.type
                 << setw(14) << fixed << setprecision(2) << t.amount
                 << setw(14) << t.balAfter << "\n";
        }
        cout << "  ─────────────────────────────────────────────────────\n";
        pause();
    }

    // ── List All Accounts (Admin) ─────────
    static void listAllAccounts() {
        clearScreen();
        cout << "\n  ════════  ALL ACCOUNTS  ════════\n";
        cout << "  (Admin view – PIN verification skipped)\n\n";
        auto list = FileManager::loadAccounts();
        if (list.empty()) { cout << "  No accounts found.\n"; pause(); return; }
        cout << left
             << setw(14) << "  AccNo"
             << setw(22) << "Name"
             << setw(10) << "Type"
             << setw(14) << "Balance(Rs.)" << "\n";
        cout << "  ────────────────────────────────────────────────\n";
        for (auto& a : list) {
            cout << "  " << left
                 << setw(14) << a.accNo
                 << setw(22) << a.holderName
                 << setw(10) << a.accountType
                 << fixed << setprecision(2) << a.balance << "\n";
        }
        pause();
    }

    // ── Change PIN ───────────────────────
    static void changePin() {
        clearScreen();
        cout << "\n  ════════  CHANGE PIN  ════════\n";
        string no;
        cout << "  Account Number : "; cin >> no;
        Account acc;
        if (!authenticate(no, acc)) { pause(); return; }

        string newPin;
        cout << "  New 4-digit PIN : "; cin >> newPin;
        if (newPin.size() != 4 || newPin.find_first_not_of("0123456789") != string::npos) {
            cout << "  [!] PIN must be exactly 4 digits.\n"; pause(); return;
        }
        strncpy(acc.pin, Account::encodePin(newPin).c_str(), 5);
        FileManager::updateAccount(acc);
        cout << "  ✔  PIN changed successfully!\n";
        pause();
    }
};

// ─────────────────────────────────────────
//  Menu
// ─────────────────────────────────────────
void printBanner() {
    cout << R"(
  ╔═══════════════════════════════════════╗
  ║     WELCOME TO C++ BANK SYSTEM        ║
  ╠═══════════════════════════════════════╣
  ║  1.  Open New Account                 ║
  ║  2.  Deposit Money                    ║
  ║  3.  Withdraw Money                   ║
  ║  4.  Balance Inquiry                  ║
  ║  5.  Mini Statement                   ║
  ║  6.  Change PIN                       ║
  ║  7.  View All Accounts  [Admin]       ║
  ║  0.  Exit                             ║
  ╚═══════════════════════════════════════╝
  Choice : )";
}

int main() {
    int choice;
    do {
        clearScreen();
        printBanner();
        if (!(cin >> choice)) {
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            choice = -1;
        }
        switch (choice) {
            case 1: BankSystem::createAccount();    break;
            case 2: BankSystem::deposit();          break;
            case 3: BankSystem::withdraw();         break;
            case 4: BankSystem::balanceInquiry();   break;
            case 5: BankSystem::miniStatement();    break;
            case 6: BankSystem::changePin();        break;
            case 7: BankSystem::listAllAccounts();  break;
            case 0: cout << "\n  Thank you for banking with us. Goodbye!\n\n"; break;
            default: cout << "\n  [!] Invalid option.\n"; pause(); break;
        }
    } while (choice != 0);

    return 0;
}
