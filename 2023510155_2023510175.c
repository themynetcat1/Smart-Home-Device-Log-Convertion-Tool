#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <libxml2/libxml/parser.h>
#include <libxml2/libxml/tree.h>
#include <json-c/json.h>
#include <stdint.h>
#include <libxml/xmlschemastypes.h>


struct _myStruct
{
    char device_id[8];
    char timestamp[25];
    float temperature;
    int humidity;
    char status[10];
    char location[20];
    char alert_level[10];
    int battery;
    char firmware_ver[16];
    int event_code;
};
typedef struct _myStruct smartLog;

void clean_line_endings(char *line, int opsys)
{
    if (opsys == 1)
    { // Windows
        char *pos;
        if ((pos = strstr(line, "\r\n")) != NULL){
            *pos = '\0';
        }
    }
    else if (opsys == 2)
    { // Linux
        char *pos;
        if ((pos = strchr(line, '\n')) != NULL){
            *pos = '\0';
        }
    }
    else if (opsys == 3)
    { // MacOS
        char *pos;
        if ((pos = strchr(line, '\r')) != NULL){
            *pos = '\0';
    
        }
    }
}

void safe_strcpy(char *dest, const char *src, size_t size)
{
    strncpy(dest, src, size - 1);
    dest[size - 1] = '\0';
}

void csvTobinary(int opsys , int seperate,char inputfile[] , char outputfile[])
{
    char *sep;
    switch (seperate)
            {
            
            case 1:
                sep = ",";
                break;
            case 2:
                sep = "\t";
                break;

            case 3:
                sep = ";";
                break;

            default:
                puts("invalid seperator");
                exit(1);
                break;
            }    
    smartLog log;
    char line[256];
    FILE *filecsv = fopen(inputfile, "r");
    FILE *fileBinary = fopen(outputfile, "wb");
    if (filecsv == NULL)
    {
        puts("error opining csv filecsv!");
        exit(1);
    }
    if (fileBinary == NULL)
    {
        puts("error opining binary filecsv!");
        exit(1);
    }

    fgets(line, sizeof(line), filecsv);
    clean_line_endings(line, opsys);

    while (fgets(line, sizeof(line), filecsv))
    {

        char *strLine = line;
        char *token;
        int count = 0;

        while ((token = strsep(&strLine, sep)) && count < 10)
        {
            clean_line_endings(line, opsys);

            switch (count)
            {
            case 0:
                safe_strcpy(log.device_id, token, sizeof(log.device_id));
                break;
            case 1:
                safe_strcpy(log.timestamp, token, sizeof(log.timestamp) - 1);
                break;

            case 2:
                log.temperature = atof(token);
                break;

            case 3:
                log.humidity = atoi(token);
                break;
            case 4:
                safe_strcpy(log.status, token, sizeof(log.status) - 1);
                break;
            case 5:
                safe_strcpy(log.location, token, sizeof(log.location) - 1);
                break;
            case 6:
                safe_strcpy(log.alert_level, token, sizeof(log.alert_level) - 1);
                break;
            case 7:
                log.battery = atoi(token);
                break;
            case 8:
                safe_strcpy(log.firmware_ver, token, sizeof(log.firmware_ver) - 1);
                break;
            case 9:
                log.event_code = atoi(token);
                break;
            }
            count++;
        }
        fwrite(&log, sizeof(smartLog), 1, fileBinary);
    }
    fclose(fileBinary);
    fclose(filecsv);
}

void binaryToXML(char outputFile[128])
{

    FILE *fileJSON = fopen("setupParams.json", "r");
    if (fileJSON == NULL)
    {
        puts("Error opening JSON!");
        exit(1);
    }
    fseek(fileJSON, 0, SEEK_END);//to find the size of the file
    long filesize = ftell(fileJSON);
    rewind(fileJSON);

    char *buffer = (char *)malloc(filesize + 1);
    fread(buffer, 1, filesize, fileJSON);
    buffer[filesize] = '\0';
    fclose(fileJSON);

    struct json_object *json = json_tokener_parse(buffer);
    if (json == NULL)
    {
        puts("Error parsing JSON!");
        exit(1);
    }

    struct json_object *obj_order, *obj_keyStart, *obj_keyEnd, *obj_dataFileName;

    if (!json_object_object_get_ex(json, "order", &obj_order) ||
        !json_object_object_get_ex(json, "keyStart", &obj_keyStart) ||
        !json_object_object_get_ex(json, "keyEnd", &obj_keyEnd) ||
        !json_object_object_get_ex(json, "dataFileName", &obj_dataFileName))
    {
        puts("Error: Missing fields in setupParams.json");
        json_object_put(json); // cleanup
        exit(1);
    }

    const char *dataFileName = json_object_get_string(obj_dataFileName);
    const char *order = json_object_get_string(obj_order);
    int keyStart = json_object_get_int(obj_keyStart);
    int keyEnd = json_object_get_int(obj_keyEnd);

    FILE *fileBinary = fopen(dataFileName, "rb"); // Read Binary File Name From JSON File
    if (fileBinary == NULL)
    {
        puts("Error opening binary file!");
        exit(1);
    }

    smartLog logs[1000]; //max 1000 entries
    int count = 0;
    while (fread(&logs[count], sizeof(smartLog), 1, fileBinary))
    {
        count++;
    }
    fclose(fileBinary);

    // Sort logs
    for (int i = 0; i < count - 1; i++)
    {
        for (int j = i + 1; j < count; j++)
        {
            char key1[10], key2[10];
            strncpy(key1, logs[i].device_id + keyStart, keyEnd - keyStart + 1);
            key1[keyEnd - keyStart + 1] = '\0';
            strncpy(key2, logs[j].device_id + keyStart, keyEnd - keyStart + 1);
            key2[keyEnd - keyStart + 1] = '\0';

            int compare = strcmp(key1, key2);
            if ((strcmp(order, "ASC") == 0 && compare > 0) || (strcmp(order, "DESC") == 0 && compare < 0))
            {
                smartLog temp = logs[i];
                logs[i] = logs[j];
                logs[j] = temp;
            }
        }
    }
    json_object_put(json);

    // Start building XML
    xmlDocPtr doc = NULL;
    xmlNodePtr root_node = NULL;

    // Initialize XML library
    LIBXML_TEST_VERSION

    char outputRootName[32];

    size_t len = strlen(outputFile);
if (len > 4) {
    strncpy(outputRootName, outputFile, len - 4);
    outputRootName[len - 4] = '\0'; 
} else {
    printf("input is not a proper xml");
    exit(1);
}
    
    // Create new XML document
    doc = xmlNewDoc(BAD_CAST "1.0");
    root_node = xmlNewNode(NULL, BAD_CAST outputRootName);
    xmlDocSetRootElement(doc, root_node);

    for (int i = 0; i < count; i++)
    {
        char idStr[10];
        sprintf(idStr, "%d", i + 1);

        xmlNodePtr entry_node = xmlNewChild(root_node, NULL, BAD_CAST "entry", NULL);
        xmlNewProp(entry_node, BAD_CAST "id", BAD_CAST idStr);

        // Device section
        xmlNodePtr device_node = xmlNewChild(entry_node, NULL, BAD_CAST "device", NULL);
        xmlNewChild(device_node, NULL, BAD_CAST "device_id", BAD_CAST logs[i].device_id);
        xmlNewChild(device_node, NULL, BAD_CAST "location", BAD_CAST logs[i].location);
        xmlNewChild(device_node, NULL, BAD_CAST "firmware_ver", BAD_CAST logs[i].firmware_ver);

        // Metrics section
        xmlNodePtr metrics_node = xmlNewChild(entry_node, NULL, BAD_CAST "metrics", NULL);
        xmlNewProp(metrics_node, BAD_CAST "status", BAD_CAST logs[i].status);
        xmlNewProp(metrics_node, BAD_CAST "alert_level", BAD_CAST logs[i].alert_level);

        char tempStr[20], humidityStr[10], batteryStr[10];
        sprintf(tempStr, "%.2f", logs[i].temperature);
        sprintf(humidityStr, "%d", logs[i].humidity);
        sprintf(batteryStr, "%d", logs[i].battery);

        xmlNewChild(metrics_node, NULL, BAD_CAST "temperature", BAD_CAST tempStr);
        xmlNewChild(metrics_node, NULL, BAD_CAST "humidity", BAD_CAST humidityStr);
        xmlNewChild(metrics_node, NULL, BAD_CAST "battery", BAD_CAST batteryStr);

        // Timestamp
        xmlNewChild(entry_node, NULL, BAD_CAST "timestamp", BAD_CAST logs[i].timestamp);

        // Event code with attributes
        uint32_t event = logs[i].event_code;
        uint32_t littleEndian = ((event & 0xFF) << 24) | ((event & 0xFF00) << 8) |
                                ((event & 0xFF0000) >> 8) | ((event & 0xFF000000) >> 24);

        char hexBig[10], hexLittle[10], decimal[20];
        sprintf(hexBig, "%08X", event);
        sprintf(hexLittle, "%08X", littleEndian);
        sprintf(decimal, "%u", littleEndian);

        char eventStr[20];
        sprintf(eventStr, "%u", event);

        xmlNodePtr event_node = xmlNewChild(entry_node, NULL, BAD_CAST "event_code", BAD_CAST eventStr);
        xmlNewProp(event_node, BAD_CAST "hexBig", BAD_CAST hexBig);
        xmlNewProp(event_node, BAD_CAST "hexLittle", BAD_CAST hexLittle);
        xmlNewProp(event_node, BAD_CAST "decimal", BAD_CAST decimal);
    }

    // Save the XML document
    xmlSaveFormatFileEnc(outputFile, doc, "UTF-8", 1);

    // Free the document
    xmlFreeDoc(doc);
    xmlCleanupParser();

    printf("Successfully generated smartlogs.xml using libxml2!\n");
}

void print_help()
{
    printf("Usage:\n");
    printf("./deviceTool <input_file> <output_file> <conversion_type> -separator <1|2|3> -opsys <1|2|3> [-h]\n");
    printf("\nArguments:\n");
    printf("<input_file>  = Source file to read from\n");
    printf("<output_file> = Target file to write to (or XSD file if validation)\n");
    printf("<conversion_type> = 1 (CSV to Binary), 2 (Binary to XML), 3 (Validate XML with XSD)\n");
    printf("-separator <1|2|3> = 1=comma, 2=tab, 3=semicolon\n");
    printf("-opsys <1|2|3> = 1=windows, 2=linux, 3=macos\n");
    printf("-h = Show help\n");
}




void validate_xml(char xmlName[20], char schemaName[20]){
    
    xmlDocPtr doc;
    xmlSchemaPtr schema = NULL;
    xmlSchemaParserCtxtPtr ctxt;
	
    char *XMLFileName = xmlName; // write your xml file here
    char *XSDFileName = schemaName; // write your xsd file here
    
    
    xmlLineNumbersDefault(1); //set line numbers, 0> no substitution, 1>substitution
    ctxt = xmlSchemaNewParserCtxt(XSDFileName); //create an xml schemas parse context
    schema = xmlSchemaParse(ctxt); //parse a schema definition resource and build an internal XML schema
    xmlSchemaFreeParserCtxt(ctxt); //free the resources associated to the schema parser context
    
    doc = xmlReadFile(XMLFileName, NULL, 0); //parse an XML file
    if (doc == NULL)
    {
        fprintf(stderr, "Could not parse %s\n", XMLFileName);
    }
    else
    {
        xmlSchemaValidCtxtPtr ctxt;  //structure xmlSchemaValidCtxt, not public by API
        int ret;
        
        ctxt = xmlSchemaNewValidCtxt(schema); //create an xml schemas validation context 
        ret = xmlSchemaValidateDoc(ctxt, doc); //validate a document tree in memory
        if (ret == 0) //validated
        {
            printf("%s validates\n", XMLFileName);
        }
        else if (ret > 0) //positive error code number
        {
            printf("%s fails to validate\n", XMLFileName);
        }
        else //internal or API error
        {
            printf("%s validation generated an internal error\n", XMLFileName);
        }
        xmlSchemaFreeValidCtxt(ctxt); //free the resources associated to the schema validation context
        xmlFreeDoc(doc);
    }
    // free the resource
    if(schema != NULL)
        xmlSchemaFree(schema); //deallocate a schema structure

    xmlSchemaCleanupTypes(); //cleanup the default xml schemas types library
    xmlCleanupParser(); //cleans memory allocated by the library itself 
    xmlMemoryDump(); //memory dump
}







int main(int argc, char const *argv[])
{
    if (argc == 2 && strcmp(argv[1], "-h") == 0)
    {
        print_help();
        return 0;
    }

    if ((argc < 7) || (argc > 8))
    {
        printf("Error: Not valid arguments.\n");
        print_help();
        return 1;
    }

    int conversion_type = 0;

    if (strcmp(argv[2], "1") == 0 || strcmp(argv[2], "2") == 0 || strcmp(argv[2], "3") == 0)
    {
        // Mode 2 (Binary to XML)
        conversion_type = atoi(argv[2]);
    }
    else if (strcmp(argv[3], "1") == 0 || strcmp(argv[3], "2") == 0 || strcmp(argv[3], "3") == 0)
    {
        // Mode 1 veya Mode 3
        conversion_type = atoi(argv[3]);
    }
    else
    {
        printf("Error: Conversion type must be 1, 2, or 3.\n");
        print_help();
        return 1;
    }

    if (conversion_type < 1 || conversion_type > 3)
    {
        printf("Error: Invalid conversion type.\n");
        return 1;
    }

    char input_file[256] = "";
    char output_file[256];
    int separator = 0;
    int opsys = 0;

    if (conversion_type == 2)
    {
        // Mode 2
        strcpy(output_file, argv[1]);
        if (strcmp(argv[3], "-separator") != 0 || strcmp(argv[5], "-opsys") != 0)
        {
            printf("Error: Flags order incorrect for Mode 2.\n");
            print_help();
            return 1;
        }
        separator = atoi(argv[4]);
        opsys = atoi(argv[6]);
    }
    else
    {
        // Mode 1 or Mode 3
        strcpy(input_file, argv[1]);
        strcpy(output_file, argv[2]);
        if (strcmp(argv[4], "-separator") != 0 || strcmp(argv[6], "-opsys") != 0)
        {
            printf("Error: Flags order incorrect for Mode 1/3.\n");
            print_help();
            return 1;
        }
        separator = atoi(argv[5]);
        opsys = atoi(argv[7]);
    }

    // Separator and opsys control
    if (separator < 1 || separator > 3)
    {
        printf("Error: Invalid separator value.\n");
        return 1;
    }
    if (opsys < 1 || opsys > 3)
    {
        printf("Error: Invalid opsys value.\n");
        return 1;
    }

    // İlgili işleme yönlendir
    if (conversion_type == 1)
    {
        printf("Starting CSV to Binary conversion!\n");
        csvTobinary(opsys , separator , input_file , output_file);
    }
    else if (conversion_type == 2)
    {
        printf("Starting Binary to XML conversion!\n");
        binaryToXML(output_file);
    }
    else if (conversion_type == 3)
    {
        printf("Starting XML Validation!\n");
        validate_xml(input_file, output_file);
    }

    
    
    return 0;
}