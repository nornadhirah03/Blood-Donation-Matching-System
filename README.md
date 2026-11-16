# 🩸 Blood Bank Inventory Management System

A console-based Blood Bank Inventory and Donation Matching System built with **C++** and **MySQL**. Designed to manage donor records, track real-time blood unit inventory, and automate ABO/Rhesus blood compatibility matching for patient transfusions.

---

## 📋 Features

* **Donor & Patient Management:** Register, update, and search donor and patient profiles.
* **Blood Compatibility Matching:** Automated matching logic using separate `BloodType` (A, B, AB, O) and `Rhesus` (+/-) attributes to verify safe donor-to-patient transfusions.
* **Inventory Tracking:** Monitor available blood units by blood group, donation date, and expiration status.
* **Transfusion & Request Processing:** Log blood requests, deduct matched units from inventory, and maintain transaction history.
* **Database Persistence:** Full CRUD operations backed by a relational MySQL database.

---

## 🛠️ Tech Stack & Tools

* **Language:** C++ (C++11 / C++17)
* **Database:** MySQL
* **Database Connector:** MySQL Connector/C++ *(or `mysql.h` C API — update based on what you used)*
* **Development Environment:** [e.g., Windows / XAMPP / MySQL Workbench / VS Code / Dev-C++]
* **Documentation:** Software Requirements Specification (SRS) & UML Diagrams (Use Case, Class, Sequence, ERD)

---

## 🗄️ Database Schema

The relational database consists of core tables handling users, inventory, and matching records:

* **`patient`**: Stores patient details including `PatientID`, `Name`, `PatientBloodType`, and `PatientRhesus`.
* **`donor`**: Tracks registered donors, contact details, eligibility status, and blood group/Rhesus factor.
* **`blood_inventory`** *(update table name)*: Tracks individual blood bags, volume, collection/expiry dates, and availability status.
* **`transfusion_record`** *(update table name)*: Logs matched donor-patient transactions.

> 💡 *Tip: Upload your ERD or UML Class Diagram image into a `/docs` folder in your repo and embed it here using `![ERD](docs/erd.png)`.*

---

## ⚙️ Setup & Installation

### 1. Prerequisites
* A C++ compiler (`g++` via MinGW or MSVC)
* MySQL Server (e.g., via **XAMPP** or standalone MySQL Server)
* MySQL C/C++ Connector libraries linked to your compiler

### 2. Database Setup
1. Start your MySQL service (e.g., via XAMPP Control Panel).
2. Open **phpMyAdmin** or **MySQL Workbench**.
3. Create a new database named `blood_bank_db` *(update with your actual DB name)*.
4. Import the provided SQL schema file:
   ```bash
   mysql -u root -p blood_bank_db < database/schema.sql
