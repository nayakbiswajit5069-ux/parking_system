#!/usr/bin/env python3
"""
Export the entire db.json content to a plain‑text file (all_data.txt).
The output is human‑readable with separate sections for users, vehicles and settings.
Usage (run from the project root):
    python Backend\\export_all_to_txt.py
"""

import json
import pathlib
import sys

PROJECT_ROOT = pathlib.Path(__file__).resolve().parent.parent
DB_PATH = PROJECT_ROOT / "Backend" / "data" / "db.json"
TXT_PATH = PROJECT_ROOT / "Backend" / "all_data.txt"

def load_db(path: pathlib.Path) -> dict:
    if not path.is_file():
        print(f"❌ Database file not found: {path}", file=sys.stderr)
        sys.exit(1)
    with path.open("r", encoding="utf-8") as f:
        return json.load(f)

def write_section(title: str, lines: list[str], file):
    file.write(f"=== {title} ===\n")
    for line in lines:
        file.write(line + "\n")
    file.write("\n")

def format_user(user: dict) -> str:
    return f"Name: {user.get('name','')}, Email: {user.get('email','')}, Phone: {user.get('phone','')}, Password: {user.get('password','')}"

def format_vehicle(v: dict) -> str:
    fields = [
        f"ID: {v.get('id','')}",
        f"Number: {v.get('number','')}",
        f"Type: {v.get('type','')}",
        f"Owner: {v.get('owner','')}",
        f"Email: {v.get('email','')}",
        f"Slot: {v.get('slot','')}",
        f"Entry: {v.get('entryTime','')}",
        f"Exit: {v.get('exitTime','')}",
        f"Fee: {v.get('fee','')}",
        f"Hours: {v.get('billableHours','')}",
        f"Status: {v.get('status','')}",
        f"Rate/hr: {v.get('ratePerHour','')}"
    ]
    return ", ".join(fields)

def format_settings(settings: dict) -> list[str]:
    lines = []
    rate = settings.get('ratePerHour')
    if rate is not None:
        lines.append(f"Rate per hour: {rate}")
    slots = settings.get('slots')
    if isinstance(slots, list):
        lines.append("Slots: " + ", ".join(slots))
    return lines

def main():
    data = load_db(DB_PATH)
    with TXT_PATH.open("w", encoding="utf-8") as out:
        # Users
        users = data.get('users', [])
        user_lines = [format_user(u) for u in users]
        write_section("Users", user_lines, out)
        # Vehicles
        vehicles = data.get('vehicles', [])
        vehicle_lines = [format_vehicle(v) for v in vehicles]
        write_section("Vehicles", vehicle_lines, out)
        # Settings
        settings = data.get('settings', {})
        setting_lines = format_settings(settings)
        write_section("Settings", setting_lines, out)
    print(f"✅ All data exported to {TXT_PATH}")

if __name__ == "__main__":
    main()
