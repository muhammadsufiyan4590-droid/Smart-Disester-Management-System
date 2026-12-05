# Smart Disaster Management System

A C++ console program with file handling, plus a small built-in website, for managing disaster
reports, affected people, emergency contacts, relief resources and rescue requests.

Written in plain C++98, so it compiles in **Dev-C++ 5.11** without changing any compiler setting.
It is a student project and a demo, not a production system.

## Features

| Module | What it stores |
|---|---|
| Disaster Reporting | name, location, type, severity, details |
| Victim Registration | name, location, contact number, needs and condition |
| Emergency Contacts | organisation, category, phone number, notes |
| Resource Management | item, category, quantity, unit, storage place |
| Rescue Request Management | requester, location, contact number, status, help needed |

- Every module supports **Add, View all, Search, Edit and Delete** (delete asks for confirmation).
- Input is checked: required fields, phone number format, whole-number quantities, fixed choices.
- Data is saved in plain text files (`disasters.txt`, `victims.txt`, `contacts.txt`,
  `resources.txt`, `rescues.txt`) in the folder where the program runs.
- On the first run the emergency contacts and a few relief resources are filled in as sample data.
- A text report (menu option 6) is shown on screen and saved as `report.txt`.

## Run it (Dev-C++)

1. Open `Smart_Disaster_Management_System.cpp` in Dev-C++.
2. Press **F11** (Compile & Run).
3. Use the menu:

```
1. Disaster Reporting
2. Victim Registration
3. Emergency Contacts
4. Resource Management
5. Rescue Request Management
6. Generate Report (text)
7. Open Website (add / edit / delete in browser)
8. Share Website online (with admin password)
0. Exit
```

It also compiles with a normal compiler:

```
g++ -std=gnu++98 -o disaster Smart_Disaster_Management_System.cpp
./disaster
```

## The website (option 7)

Option 7 starts a tiny web server **inside the C++ program** and opens
`http://localhost:8080` in your browser. In the browser you can add, edit, delete and search
records, and see counts and charts. Everything you change is saved by the C++ program in the
same `.txt` files, so the console menu and the website always show the same data.

- It only listens on your own computer (`localhost`).
- Use the **Stop server** button on the page to go back to the menu.
- The website works only while the program is running at option 7.

## Sharing the website with other people

**Option 8 (temporary link).** The program asks for an admin password (at least 8 characters),
then you expose the port with a tunnel tool such as ngrok (`ngrok http 8080`).
Anyone with the link can view; only the admin password allows add, edit and delete.
Victim and rescue details contain personal data, so they are shown only after admin login.

**Server mode (hosting).** `Dockerfile` builds the program and starts it as
`./app --server`. Settings come from environment variables:

| Variable | Meaning |
|---|---|
| `ADMIN_PASSWORD` | required, at least 8 characters |
| `PORT` | port to listen on (default 8080; hosting services usually set it) |
| `DATA_DIR` | optional folder for the `.txt` files |

Notes:

- There is **no built-in HTTPS**. Use a tunnel or hosting service that provides HTTPS, and never
  expose the plain `http://` server directly to the internet.
- The server handles one request at a time and is meant for demos.
- On many free hosting plans the disk is temporary, so the `.txt` files can be lost when the
  service restarts. Use a persistent disk (`DATA_DIR`) if you need the data to stay.

## Project files

| File | Purpose |
|---|---|
| `Smart_Disaster_Management_System.cpp` | the whole program (console menu, file handling, web server, website page) |
| `Dockerfile` | builds and starts the program in server mode for hosting |
| `.gitignore` | keeps the data files (`*.txt`) and `*.exe` out of the repository |

## Privacy

Do not upload the data files. They can contain real names and phone numbers.
Use made-up data for demos and screenshots.
