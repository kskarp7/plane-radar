// Aircraft type table: ICAO type code -> friendly name + silhouette shape.
#pragma once
#include <Arduino.h>

enum Shape : uint8_t { SH_NARROW, SH_WIDE, SH_QUAD, SH_REARJET, SH_TPROP, SH_PISTON, SH_HELI, SH_FIGHTER };

struct TypeInfo { const char* code; const char* name; Shape shape; };

static const TypeInfo TYPES[] = {
  // Airbus
  {"A318","Airbus A318",SH_NARROW},{"A319","Airbus A319",SH_NARROW},{"A320","Airbus A320",SH_NARROW},
  {"A321","Airbus A321",SH_NARROW},{"A19N","Airbus A319neo",SH_NARROW},{"A20N","Airbus A320neo",SH_NARROW},
  {"A21N","Airbus A321neo",SH_NARROW},{"BCS1","Airbus A220-100",SH_NARROW},{"BCS3","Airbus A220-300",SH_NARROW},
  {"A306","Airbus A300",SH_WIDE},{"A310","Airbus A310",SH_WIDE},{"A332","Airbus A330-200",SH_WIDE},
  {"A333","Airbus A330-300",SH_WIDE},{"A338","Airbus A330-800",SH_WIDE},{"A339","Airbus A330-900",SH_WIDE},
  {"A342","Airbus A340-200",SH_QUAD},{"A343","Airbus A340-300",SH_QUAD},{"A346","Airbus A340-600",SH_QUAD},
  {"A359","Airbus A350-900",SH_WIDE},{"A35K","Airbus A350-1000",SH_WIDE},{"A388","Airbus A380",SH_QUAD},
  // Boeing
  {"B712","Boeing 717",SH_REARJET},{"B733","Boeing 737-300",SH_NARROW},{"B734","Boeing 737-400",SH_NARROW},
  {"B735","Boeing 737-500",SH_NARROW},{"B736","Boeing 737-600",SH_NARROW},{"B737","Boeing 737-700",SH_NARROW},
  {"B738","Boeing 737-800",SH_NARROW},{"B739","Boeing 737-900",SH_NARROW},{"B37M","Boeing 737 MAX 7",SH_NARROW},
  {"B38M","Boeing 737 MAX 8",SH_NARROW},{"B39M","Boeing 737 MAX 9",SH_NARROW},{"B3XM","Boeing 737 MAX 10",SH_NARROW},
  {"B752","Boeing 757-200",SH_NARROW},{"B753","Boeing 757-300",SH_NARROW},{"B762","Boeing 767-200",SH_WIDE},
  {"B763","Boeing 767-300",SH_WIDE},{"B764","Boeing 767-400",SH_WIDE},{"B772","Boeing 777-200",SH_WIDE},
  {"B77L","Boeing 777-200LR",SH_WIDE},{"B773","Boeing 777-300",SH_WIDE},{"B77W","Boeing 777-300ER",SH_WIDE},
  {"B778","Boeing 777-8",SH_WIDE},{"B779","Boeing 777-9",SH_WIDE},{"B788","Boeing 787-8",SH_WIDE},
  {"B789","Boeing 787-9",SH_WIDE},{"B78X","Boeing 787-10",SH_WIDE},{"B744","Boeing 747-400",SH_QUAD},
  {"B748","Boeing 747-8",SH_QUAD},{"MD11","MD-11",SH_WIDE},{"DC10","DC-10",SH_WIDE},
  {"MD88","MD-88",SH_REARJET},{"MD90","MD-90",SH_REARJET},
  // Regional
  {"E170","Embraer E170",SH_NARROW},{"E75L","Embraer E175",SH_NARROW},{"E75S","Embraer E175",SH_NARROW},
  {"E190","Embraer E190",SH_NARROW},{"E195","Embraer E195",SH_NARROW},{"E290","Embraer E190-E2",SH_NARROW},
  {"E295","Embraer E195-E2",SH_NARROW},{"E135","Embraer ERJ-135",SH_REARJET},{"E145","Embraer ERJ-145",SH_REARJET},
  {"CRJ2","Bombardier CRJ200",SH_REARJET},{"CRJ7","Bombardier CRJ700",SH_REARJET},
  {"CRJ9","Bombardier CRJ900",SH_REARJET},{"CRJX","Bombardier CRJ1000",SH_REARJET},
  {"AT43","ATR 42",SH_TPROP},{"AT45","ATR 42",SH_TPROP},{"AT72","ATR 72",SH_TPROP},{"AT75","ATR 72",SH_TPROP},
  {"AT76","ATR 72",SH_TPROP},{"DH8A","Dash 8-100",SH_TPROP},{"DH8B","Dash 8-200",SH_TPROP},
  {"DH8C","Dash 8-300",SH_TPROP},{"DH8D","Dash 8 Q400",SH_TPROP},{"SF34","Saab 340",SH_TPROP},
  // Turboprops / utility
  {"B190","Beech 1900",SH_TPROP},{"BE9L","King Air 90",SH_TPROP},{"BE20","King Air 200",SH_TPROP},
  {"BE30","King Air 300",SH_TPROP},{"B350","King Air 350",SH_TPROP},{"PC12","Pilatus PC-12",SH_TPROP},
  {"C208","Cessna Caravan",SH_TPROP},{"TBM7","Daher TBM 700",SH_TPROP},{"TBM8","Daher TBM 850",SH_TPROP},
  {"TBM9","Daher TBM 900",SH_TPROP},{"P46T","Piper M500/M600",SH_TPROP},{"C130","C-130 Hercules",SH_TPROP},
  {"V22","V-22 Osprey",SH_TPROP},{"TEX2","T-6 Texan II",SH_TPROP},
  // Business jets
  {"C510","Citation Mustang",SH_REARJET},{"C525","CitationJet CJ1",SH_REARJET},{"C25A","Citation CJ2",SH_REARJET},
  {"C25B","Citation CJ3",SH_REARJET},{"C25C","Citation CJ4",SH_REARJET},{"C550","Citation II",SH_REARJET},
  {"C560","Citation V",SH_REARJET},{"C56X","Citation Excel",SH_REARJET},{"C680","Citation Sovereign",SH_REARJET},
  {"C68A","Citation Latitude",SH_REARJET},{"C700","Citation Longitude",SH_REARJET},{"C750","Citation X",SH_REARJET},
  {"E50P","Phenom 100",SH_REARJET},{"E55P","Phenom 300",SH_REARJET},{"E545","Praetor 500",SH_REARJET},
  {"E550","Praetor 600",SH_REARJET},{"CL30","Challenger 300",SH_REARJET},{"CL35","Challenger 350",SH_REARJET},
  {"CL60","Challenger 650",SH_REARJET},{"GLF4","Gulfstream IV",SH_REARJET},{"GLF5","Gulfstream G550",SH_REARJET},
  {"GLF6","Gulfstream G650",SH_REARJET},{"GA6C","Gulfstream G600",SH_REARJET},{"GA7C","Gulfstream G700",SH_REARJET},
  {"GLEX","Global Express",SH_REARJET},{"GL5T","Global 5000",SH_REARJET},{"GL7T","Global 7500",SH_REARJET},
  {"F2TH","Falcon 2000",SH_REARJET},{"FA7X","Falcon 7X",SH_REARJET},{"FA8X","Falcon 8X",SH_REARJET},
  {"FA50","Falcon 50",SH_REARJET},{"FA6X","Falcon 6X",SH_REARJET},{"C650","Citation III",SH_REARJET},{"LJ35","Learjet 35",SH_REARJET},{"LJ45","Learjet 45",SH_REARJET},
  {"LJ60","Learjet 60",SH_REARJET},{"LJ75","Learjet 75",SH_REARJET},{"H25B","Hawker 800",SH_REARJET},
  {"HDJT","HondaJet",SH_REARJET},{"SF50","Cirrus Vision Jet",SH_REARJET},{"PC24","Pilatus PC-24",SH_REARJET},
  // Piston singles & twins
  {"C150","Cessna 150",SH_PISTON},{"C152","Cessna 152",SH_PISTON},{"C172","Cessna 172 Skyhawk",SH_PISTON},
  {"C182","Cessna 182 Skylane",SH_PISTON},{"C206","Cessna 206",SH_PISTON},{"C210","Cessna 210",SH_PISTON},
  {"P28A","Piper Cherokee",SH_PISTON},{"P28B","Piper Cherokee",SH_PISTON},{"P28R","Piper Arrow",SH_PISTON},
  {"PA32","Piper Saratoga",SH_PISTON},{"PA34","Piper Seneca",SH_PISTON},{"PA44","Piper Seminole",SH_PISTON},
  {"PA46","Piper Malibu",SH_PISTON},{"SR20","Cirrus SR20",SH_PISTON},{"SR22","Cirrus SR22",SH_PISTON},
  {"S22T","Cirrus SR22T",SH_PISTON},{"BE35","Beech Bonanza",SH_PISTON},{"BE36","Beech Bonanza",SH_PISTON},
  {"BE58","Beech Baron",SH_PISTON},{"DA40","Diamond DA40",SH_PISTON},{"DA42","Diamond DA42",SH_PISTON},
  {"M20P","Mooney M20",SH_PISTON},{"M20T","Mooney M20",SH_PISTON},{"C310","Cessna 310",SH_PISTON},
  {"P32R","Piper Lance",SH_PISTON},{"PA31","Piper Navajo",SH_PISTON},{"PA25","Piper Pawnee",SH_PISTON},
  {"J5","Piper Cub",SH_PISTON},{"J3","Piper Cub",SH_PISTON},{"C82T","Cessna T182",SH_PISTON},{"SHIP","Airship",SH_PISTON},{"PA28","Piper Cherokee",SH_PISTON},{"C177","Cessna Cardinal",SH_PISTON},
  // Helicopters
  {"R22","Robinson R22",SH_HELI},{"R44","Robinson R44",SH_HELI},{"R66","Robinson R66",SH_HELI},
  {"EC30","Airbus H130",SH_HELI},{"EC35","Airbus H135",SH_HELI},{"EC45","Airbus H145",SH_HELI},
  {"AS50","Airbus AS350",SH_HELI},{"B06","Bell 206",SH_HELI},{"B407","Bell 407",SH_HELI},
  {"B429","Bell 429",SH_HELI},{"S76","Sikorsky S-76",SH_HELI},{"H60","UH-60 Black Hawk",SH_HELI},
  {"A139","Leonardo AW139",SH_HELI},{"A109","Leonardo AW109",SH_HELI},
  // Military / heavy
  {"C17","C-17 Globemaster",SH_QUAD},{"K35R","KC-135",SH_QUAD},{"C5M","C-5 Galaxy",SH_QUAD},
  {"P8","P-8 Poseidon",SH_NARROW},{"F16","F-16 Falcon",SH_FIGHTER},{"F18","F/A-18 Hornet",SH_FIGHTER},
  {"F35","F-35 Lightning",SH_FIGHTER},{"F15","F-15 Eagle",SH_FIGHTER},{"F22","F-22 Raptor",SH_FIGHTER},
};

static const TypeInfo* lookupType(const char* code) {
  if (!code || !code[0]) return nullptr;
  for (const TypeInfo& t : TYPES) if (strcmp(t.code, code) == 0) return &t;
  return nullptr;
}

// Fallback when the type code isn't in the table: use the ADS-B emitter category.
static Shape shapeForCategory(const char* cat) {
  if (!cat || !cat[0]) return SH_NARROW;
  if (strcmp(cat, "A1") == 0) return SH_PISTON;
  if (strcmp(cat, "A2") == 0) return SH_REARJET;
  if (strcmp(cat, "A5") == 0) return SH_WIDE;
  if (strcmp(cat, "A6") == 0) return SH_FIGHTER;
  if (strcmp(cat, "A7") == 0) return SH_HELI;
  return SH_NARROW;
}
