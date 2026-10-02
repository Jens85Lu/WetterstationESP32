#include "sd_manager.h"
#include <Arduino.h>
#include <SD.h>
#include <ArduinoJson.h>
#include "time_manager.h"
#include "mqtt.h"

#define SD_CS 5

static bool sdReady = false;

static unsigned long lastSDWrite = 0;

bool sd_wasRecentlyWritten()
{
    return (millis() - lastSDWrite) < 2000;
}

// =========================
// SD initialisieren
// =========================

void sd_init()
{
    Serial.println("SD Initialisierung...");

    for (int i = 0; i < 3; i++)
    {
        Serial.print("Versuch ");
        Serial.println(i + 1);

        if (SD.begin(SD_CS))
        {
            sdReady = true;

            Serial.println("SD Karte bereit.");

            return;
        }

        Serial.println("SD Initialisierung fehlgeschlagen.");

        delay(500);
    }

    sdReady = false;

    Serial.println(
        "FEHLER: SD-Karte konnte nicht initialisiert werden!"
    );
}

// =========================
// SD Status
// =========================

bool sd_isReady()
{
    return sdReady;
}

// ==================================
// Jahresverzeichnis sicherstellen
// ==================================

bool sd_ensureFolder(int year, int month)
{
    if (!SD.exists("/weather"))
    {
        if (!SD.mkdir("/weather"))
        {
            Serial.println(
                "FEHLER: /weather konnte nicht angelegt werden!"
            );

            return false;
        }
    }

    String yearPath = "/weather/" + String(year);

    if (!SD.exists(yearPath))
    {
        if (!SD.mkdir(yearPath))
        {
            Serial.print(
                "FEHLER: Jahresordner konnte nicht angelegt werden: "
            );
            Serial.println(yearPath);

            return false;
        }
    }

    char monthName[3];
    snprintf(monthName, sizeof(monthName), "%02d", month);

    String monthPath = yearPath + "/" + String(monthName);

    if (!SD.exists(monthPath))
    {
        if (!SD.mkdir(monthPath))
        {
            Serial.print(
                "FEHLER: Monatsordner konnte nicht angelegt werden: "
            );
            Serial.println(monthPath);

            return false;
        }
    }

    return true;
}

// =========================
// Daten speichern
// =========================

void sd_saveData(
    const AppData& app,
    float meanTemp,
    float meanHumidity,
    float meanPressure
)
{
    if (!sdReady)
    {
        Serial.println(
            "SD nicht bereit - Speichern uebersprungen."
        );

        return;
    }

    if (!app.timeValid)
    {
        Serial.println(
            "Weltzeit nicht gueltig - Speichern uebersprungen."
        );

        return;
    }

    if (!sd_ensureFolder(app.year, app.month))
    {
        return;
    }

    // Dateiname bestimmen

    String timestamp = getTimestamp(app);
    String filePath = sd_getFilePath(timestamp);

    bool fileExists = SD.exists(filePath.c_str());

    // Tages-Datei öffnen

    File file = SD.open(
        filePath.c_str(),
        FILE_APPEND
    );

    if (!file)
    {
        Serial.print(
            "FEHLER: Tages-Datei konnte nicht geoeffnet werden: "
        );
        Serial.println(filePath.c_str());

        sdReady = false;
        return;
    }

    // Header nur bei neuer Datei schreiben

    if (!fileExists)
    {
        file.println(
            "Zeit,Temperatur,Feuchte,Druck,Millis"
        );

        Serial.print("SD: Neue Tages-Datei angelegt: ");
        Serial.println(filePath.c_str());
    }

    // Datei schreiben

    file.print(timestamp);

    file.print(",");
    file.print(meanTemp, 2);

    file.print(",");
    file.print(meanHumidity, 2);

    file.print(",");
    file.print(meanPressure, 2);

    file.print(",");
    file.println(millis());

    file.close();

    lastSDWrite = millis();

    Serial.print("SD: Messwert gespeichert: ");
    Serial.println(timestamp);
    Serial.print("T= ");
    Serial.print(meanTemp);
    Serial.print(", ");
    Serial.print("H= ");
    Serial.print(meanHumidity);
    Serial.print(", ");
    Serial.print("P= ");
    Serial.println(meanPressure);
}

String sd_getFirstTimestamp()
{
    File weatherDir = SD.open("/weather");

    if (!weatherDir || !weatherDir.isDirectory())
    {
        Serial.println("FEHLER: /weather konnte nicht geoeffnet werden.");
        return "";
    }

    // --------------------------------------------------
    // 1. Kleinstes Jahr suchen
    // --------------------------------------------------

    int minYear = 0;
    bool foundYear = false;

    File entry;

    while (entry = weatherDir.openNextFile())
    {
        if (!entry.isDirectory())
        {
            entry.close();
            continue;
        }

        String name = entry.name();

        // Nur Jahresordner berücksichtigen
        int currentYear = name.substring(
            name.lastIndexOf('/') + 1
        ).toInt();

        entry.close();

        if (!foundYear || currentYear < minYear)
        {
            minYear = currentYear;
            foundYear = true;
        }
    }

    weatherDir.close();

    if (!foundYear)
    {
        Serial.println("FEHLER: Kein Jahresordner gefunden.");
        return "";
    }

    // --------------------------------------------------
    // 2. Kleinsten Monat suchen
    // --------------------------------------------------

    String yearPath =
        "/weather/" + String(minYear);

    File yearDir = SD.open(yearPath);

    if (!yearDir || !yearDir.isDirectory())
    {
        Serial.println("FEHLER: Jahresordner konnte nicht geoeffnet werden.");
        return "";
    }

    int minMonth = 0;
    bool foundMonth = false;

    while (entry = yearDir.openNextFile())
    {
        if (!entry.isDirectory())
        {
            entry.close();
            continue;
        }

        String name = entry.name();

        int currentMonth = name.substring(
            name.lastIndexOf('/') + 1
        ).toInt();

        entry.close();

        if (!foundMonth || currentMonth < minMonth)
        {
            minMonth = currentMonth;
            foundMonth = true;
        }
    }

    yearDir.close();

    if (!foundMonth)
    {
        Serial.println("FEHLER: Kein Monatsordner gefunden.");
        return "";
    }

    // --------------------------------------------------
    // 3. Kleinste Tagesdatei suchen
    // --------------------------------------------------

    char monthName[3];

    snprintf(
        monthName,
        sizeof(monthName),
        "%02d",
        minMonth
    );

    String monthPath =
        yearPath + "/" + String(monthName);

    File monthDir = SD.open(monthPath);

    if (!monthDir || !monthDir.isDirectory())
    {
        Serial.println(
            "FEHLER: Monatsordner konnte nicht geoeffnet werden."
        );

        return "";
    }

    String firstFile = "";
    String firstDate = "";

    while (entry = monthDir.openNextFile())
    {
        if (entry.isDirectory())
        {
            entry.close();
            continue;
        }

        String name = entry.name();

        if (name.endsWith(".csv"))
        {
            // Dateiname:
            // weather_2026-09-21.csv

            int start = name.indexOf("weather_");

            if (start != -1)
            {
                String date =
                    name.substring(
                        start + 8,
                        start + 18
                    );

                if (firstDate == "" ||
                    date < firstDate)
                {
                    firstDate = date;
                    firstFile = name;
                }
            }
        }

        entry.close();
    }

    monthDir.close();

    if (firstFile == "")
    {
        Serial.println(
            "FEHLER: Keine Tagesdatei gefunden."
        );

        return "";
    }

    Serial.print("Erste Tagesdatei: ");
    Serial.println(firstFile);

    // --------------------------------------------------
    // 4. Erste Datenzeile lesen
    // --------------------------------------------------

    String filePath = monthPath + "/" + firstFile;

    File file = SD.open(
        filePath.c_str(),
        FILE_READ
    );

    if (!file)
    {
        Serial.println("FEHLER: Erste Tagesdatei konnte nicht geoeffnet werden.");
        return "";
    }

    while (file.available())
    {
        String line = file.readStringUntil('\n');
        line.trim();

        // Header überspringen
        if (line == "Zeit,Temperatur,Feuchte,Druck,Millis")
        {
            continue;
        }

        if (line.length() == 0)
        {
            continue;
        }

        int comma = line.indexOf(',');

        if (comma == -1)
        {
            continue;
        }

        String timestamp = line.substring(0, comma);

        file.close();

        return timestamp;
    }

    file.close();

    Serial.println("FEHLER: Keine Messdaten in erster Tagesdatei.");
    return "";
}

String sd_getLastTimestamp()
{
    File weatherDir = SD.open("/weather");

    if (!weatherDir || !weatherDir.isDirectory())
    {
        Serial.println("FEHLER: /weather konnte nicht geoeffnet werden.");
        return "";
    }

    // --------------------------------------------------
    // 1. Groesstes Jahr suchen
    // --------------------------------------------------

    int maxYear = 0;
    bool foundYear = false;

    File entry;

    while (entry = weatherDir.openNextFile())
    {
        if (!entry.isDirectory())
        {
            entry.close();
            continue;
        }

        String name = entry.name();

        int currentYear = name.substring(
            name.lastIndexOf('/') + 1
        ).toInt();

        entry.close();

        if (!foundYear || currentYear > maxYear)
        {
            maxYear = currentYear;
            foundYear = true;
        }
    }

    weatherDir.close();

    if (!foundYear)
    {
        Serial.println("FEHLER: Kein Jahresordner gefunden.");
        return "";
    }

    // --------------------------------------------------
    // 2. Groessten Monat suchen
    // --------------------------------------------------

    String yearPath =
        "/weather/" + String(maxYear);

    File yearDir = SD.open(yearPath);

    if (!yearDir || !yearDir.isDirectory())
    {
        Serial.println("FEHLER: Jahresordner konnte nicht geoeffnet werden.");
        return "";
    }

    int maxMonth = 0;
    bool foundMonth = false;

    while (entry = yearDir.openNextFile())
    {
        if (!entry.isDirectory())
        {
            entry.close();
            continue;
        }

        String name = entry.name();

        int currentMonth = name.substring(
            name.lastIndexOf('/') + 1
        ).toInt();

        entry.close();

        if (!foundMonth || currentMonth > maxMonth)
        {
            maxMonth = currentMonth;
            foundMonth = true;
        }
    }

    yearDir.close();

    if (!foundMonth)
    {
        Serial.println("FEHLER: Kein Monatsordner gefunden.");
        return "";
    }

    // --------------------------------------------------
    // 3. Groesste Tagesdatei suchen
    // --------------------------------------------------

    char monthName[3];

    snprintf(
        monthName,
        sizeof(monthName),
        "%02d",
        maxMonth
    );

    String monthPath =
        yearPath + "/" + String(monthName);

    File monthDir = SD.open(monthPath);

    if (!monthDir || !monthDir.isDirectory())
    {
        Serial.println(
            "FEHLER: Monatsordner konnte nicht geoeffnet werden."
        );

        return "";
    }

    String lastFile = "";
    String lastDate = "";

    while (entry = monthDir.openNextFile())
    {
        if (entry.isDirectory())
        {
            entry.close();
            continue;
        }

        String name = entry.name();

        if (name.endsWith(".csv"))
        {
            // Dateiname:
            // weather_2026-09-23.csv

            int start = name.indexOf("weather_");

            if (start != -1)
            {
                String date =
                    name.substring(
                        start + 8,
                        start + 18
                    );

                if (lastDate == "" ||
                    date > lastDate)
                {
                    lastDate = date;
                    lastFile = name;
                }
            }
        }

        entry.close();
    }

    monthDir.close();

    if (lastFile == "")
    {
        Serial.println(
            "FEHLER: Keine Tagesdatei gefunden."
        );

        return "";
    }

    Serial.print("Letzte Tagesdatei: ");
    Serial.println(lastFile);

    // --------------------------------------------------
    // 4. Letzten Zeitstempel der Datei lesen
    // --------------------------------------------------

    String filePath = monthPath + "/" + lastFile;

    File file = SD.open(
        filePath.c_str(),
        FILE_READ
    );

    if (!file)
    {
        Serial.println("FEHLER: Letzte Tagesdatei konnte nicht geoeffnet werden.");
        return "";
    }

    String lastTimestamp = "";

    while (file.available())
    {
        String line = file.readStringUntil('\n');
        line.trim();

        // Header überspringen
        if (line == "Zeit,Temperatur,Feuchte,Druck,Millis")
        {
            continue;
        }

        if (line.length() == 0)
        {
            continue;
        }

        int comma = line.indexOf(',');

        if (comma == -1)
        {
            continue;
        }

        lastTimestamp = line.substring(0, comma);
    }

    file.close();

    if (lastTimestamp == "")
    {
        Serial.println("FEHLER: Keine Messdaten in letzter Tagesdatei.");
        return "";
    }

    return lastTimestamp;
}

String sd_getSyncInfo()
{
    if (!sdReady)
        return "{\"error\":\"sd not ready\"}";

   String firstTimestamp = sd_getFirstTimestamp();
   String lastTimestamp = sd_getLastTimestamp();

   if (
        firstTimestamp.length() == 0 ||
        lastTimestamp.length() == 0
    )
    {
        return "{\"error\":\"no weather data found\"}";
    }

    JsonDocument doc;

    doc["type"] = "sync_info";
    doc["first"] = firstTimestamp;
    doc["last"] = lastTimestamp;

    String output;

    serializeJson(doc, output);

    return output;
}

String sd_getFilePath(const String& timestamp)
{
    String year =
        timestamp.substring(0, 4);

    String month =
        timestamp.substring(5, 7);

    String day =
        timestamp.substring(8, 10);

    String filename =
        "/weather/" +
        year +
        "/" +
        month +
        "/weather_" +
        year +
        "-" +
        month +
        "-" +
        day +
        ".csv";

    return filename;
}

void sd_readHistoryMQTT(JsonObject& interval)
{
    JsonDocument doc;
    doc["type"] = "history";
    JsonArray history = doc["history"].to<JsonArray>();

    const char* from = interval["from"];
    const char* to = interval["to"];

    String fromFull = String(from) + ":00";
    String toFull = String(to) + ":59";

    int count = 0;
    int chunk = 0;

    Serial.println("Empfangenes Intervall:");

    Serial.print("  from: ");
    Serial.println(from);

    Serial.print("  to:   ");
    Serial.println(to);

    String filePath = sd_getFilePath(from);

    Serial.print("Lese Tages-Datei: ");
    Serial.println(filePath.c_str());

    File file = SD.open(
        filePath.c_str(),
        FILE_READ
    );

    if (file)
    {
        while(file.available())
        {
            String line = file.readStringUntil('\n');
            line.trim();

            // Header überspringen
            if(line == "Zeit,Temperatur,Feuchte,Druck,Millis")
                continue;

            int comma1 = line.indexOf(',');
            int comma2 = line.indexOf(',', comma1 + 1);
            int comma3 = line.indexOf(',', comma2 + 1);
            int comma4 = line.indexOf(',', comma3 + 1);

            if(comma1 == -1 || comma2 == -1 || comma3 == -1 || comma4 == -1)
                continue;

            String timestamp = line.substring(0, comma1);

            // Leere Zeilen ignorieren
            if(timestamp.startsWith("0"))
                continue;

            if (timestamp < fromFull ||
                timestamp > toFull)
            {
                continue;
            }

            float temperature =
                line.substring(
                    comma1 + 1,
                    comma2
                ).toFloat();

            float humidity =
                line.substring(
                    comma2 + 1,
                    comma3
                ).toFloat();

            float pressure =
                line.substring(
                    comma3 + 1,
                    comma4
                ).toFloat();

            JsonObject entry =
                history.add<JsonObject>();
            
            entry["timestamp"] = timestamp;
            entry["temperature"] = temperature;
            entry["humidity"] = humidity;
            entry["pressure"] = pressure;

            count++;
            if(count == 10)
            {
                chunk++;
                Serial.print("Chunk: ");
                Serial.print(chunk);
                Serial.println(" gesendet.");
                doc["chunk"] = chunk;
                doc["last"] = false;

                String output;
                serializeJson(doc, output);

                mqttClient.publish(
                    "weather/history/data",
                    output.c_str()
                );
                history.clear();
                count = 0;
            }
        }
        
        file.close();
    }
    else
    {
        Serial.print("Tages-Datei konnte nicht geoeffnet werden: ");
        Serial.println(filePath.c_str());
    }

    // Restliche Daten senden, falls vorhanden
    if (count > 0)
    {
        chunk++;
        Serial.print("Letzter Chunk ");
        Serial.print("Nr.: ");
        Serial.print(chunk);
        Serial.println("gesendet.");
        doc["last"] = true;
        doc["chunk"] = chunk;

        String output;
        serializeJson(doc, output);

        mqttClient.publish(
            "weather/history/data",
            output.c_str()
        );
    }
    else
    {
        // Der letzte Chunk war exakt voll.
        // Deshalb noch eine Abschlussnachricht senden.

        chunk++;

        doc["chunk"] = chunk;
        doc["last"] = true;

        String output;
        serializeJson(doc, output);

        mqttClient.publish(
            "weather/history/data",
            output.c_str()
        );
    }
}

void sd_readHistory(
    String from,
    String to,
    std::function<void(const String&)> sendChunk)
{    
    bool firstEntry = true; //First entry of streamed JSON string

    String filePath = sd_getFilePath(from);

    File file = SD.open(
        filePath.c_str(),
        FILE_READ
    );

    Serial.print("Lese Datei: ");
    Serial.println(filePath.c_str());

    if (file)
    {
        Serial.println("Datei erfolgreich geöffnet");
    }
    else
    {
        Serial.println("Datei konnte NICHT geöffnet werden");
    }

    if (file)
    {
        while (file.available())
        {
            String line = file.readStringUntil('\n');

            line.trim();

            // Header überspringen
            if (line ==
                "Zeit,Temperatur,Feuchte,Druck,Millis")
            {
                continue;
            }

            int comma1 =
                line.indexOf(',');

            int comma2 =
                line.indexOf(
                    ',',
                    comma1 + 1
                );

            int comma3 =
                line.indexOf(
                    ',',
                    comma2 + 1
                );

            int comma4 =
                line.indexOf(
                    ',',
                    comma3 + 1
                );

            if (comma1 == -1 ||
                comma2 == -1 ||
                comma3 == -1 ||
                comma4 == -1)
            {
                continue;
            }

            String timestamp =
                line.substring(
                    0,
                    comma1
                );

            if (timestamp.startsWith("0"))
            {
                continue;
            }

            String fromTimestamp =
                from + ":00";

            String toTimestamp =
                to + ":59";

            if (timestamp > toTimestamp)
            {
                break;
            }

            if (timestamp < fromTimestamp)
            {
                continue;
            }

            float temperature =
                line.substring(
                    comma1 + 1,
                    comma2
                ).toFloat();

            float humidity =
                line.substring(
                    comma2 + 1,
                    comma3
                ).toFloat();

            float pressure =
                line.substring(
                    comma3 + 1,
                    comma4
                ).toFloat();

            JsonDocument entry;

            entry["timestamp"] = timestamp;
            entry["temperature"] = temperature;
            entry["humidity"] = humidity;
            entry["pressure"] = pressure;

            String json;

            serializeJson(entry.as<JsonObject>(), json);

            if (!firstEntry)
            {
                sendChunk(",");
            }

            firstEntry = false;

            sendChunk(json);
        }

        file.close();
    }
}