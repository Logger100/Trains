/*
 * ================================================================
 * MiniOS
 * Casio fx-9860G / fx-9750GII style legacy SDK
 *
 * Features:
 *   - Desktop
 *   - File Manager
 *   - Applications Manager
 *   - G1A detection
 *   - Storage information
 *   - Settings
 *   - About
 *
 * IMPORTANT:
 *   The public legacy SDK does not provide a documented function
 *   for launching an arbitrary G1A from another G1A.
 *
 *   LaunchG1A() is therefore isolated at the bottom of this file.
 * ================================================================
 */

#include "fxlib.h"

/* ================================================================
 * CONFIGURATION
 * ================================================================ */

#define MAX_FILES       64
#define MAX_APPS        32
#define MAX_FILENAME    32

#define ITEMS_PER_PAGE   6

/* ================================================================
 * DATA TYPES
 * ================================================================ */

typedef struct
{
    char name[MAX_FILENAME];
    unsigned long size;
    int directory;
} FileEntry;

typedef struct
{
    char name[MAX_FILENAME];
    unsigned long size;
} AppEntry;

/* ================================================================
 * GLOBAL DATA
 * ================================================================ */

static FileEntry g_files[MAX_FILES];
static AppEntry g_apps[MAX_APPS];

static int g_file_count;
static int g_app_count;

/* ================================================================
 * BASIC DISPLAY
 * ================================================================ */

static void ScreenClear(void)
{
    Bdisp_AllClr_DDVRAM();
}

static void ScreenDraw(void)
{
    Bdisp_PutDisp_DD();
}

static void Text(int x, int y, const char *text)
{
    PrintXY(
        x,
        y,
        (const unsigned char *)text,
        0
    );
}

static void TextInverse(int x, int y, const char *text)
{
    PrintXY(
        x,
        y,
        (const unsigned char *)text,
        1
    );
}

static void WaitKey(void)
{
    unsigned int key;

    GetKey(&key);
}

/* ================================================================
 * STRING FUNCTIONS
 * ================================================================ */

static int StringLength(const char *text)
{
    int length;

    length = 0;

    while (text[length] != 0)
        length++;

    return length;
}

static void StringCopy(
    char *destination,
    const char *source
)
{
    int i;

    i = 0;

    while (source[i] != 0)
    {
        destination[i] = source[i];
        i++;
    }

    destination[i] = 0;
}

static int StringEquals(
    const char *a,
    const char *b
)
{
    int i;

    i = 0;

    while (a[i] != 0 || b[i] != 0)
    {
        if (a[i] != b[i])
            return 0;

        i++;
    }

    return 1;
}

/* ================================================================
 * CONVERT NORMAL ASCII TO FONTCHARACTER
 *
 * This replaces Bfile_StrToName_ncpy(), which isn't available in
 * the SDK installation shown in your build log.
 * ================================================================ */

static void MakePath(
    FONTCHARACTER *destination,
    const char *source
)
{
    int i;

    i = 0;

    while (source[i] != 0)
    {
        destination[i] =
            (FONTCHARACTER)source[i];

        i++;
    }

    destination[i] = 0;
}

/* ================================================================
 * CONVERT FONTCHARACTER TO ASCII
 * ================================================================ */

static void FontNameToAscii(
    FONTCHARACTER *source,
    char *destination,
    int maximum
)
{
    int i;

    i = 0;

    while (i < maximum - 1)
    {
        if (source[i] == 0)
            break;

        destination[i] =
            (char)source[i];

        i++;
    }

    destination[i] = 0;
}

/* ================================================================
 * INTEGER -> STRING
 * ================================================================ */

static void UnsignedToString(
    unsigned long value,
    char *output
)
{
    char temp[16];

    int count;
    int i;

    count = 0;

    if (value == 0)
    {
        output[0] = '0';
        output[1] = 0;
        return;
    }

    while (value > 0)
    {
        temp[count] =
            (char)('0' + (value % 10));

        value /= 10;

        count++;
    }

    for (i = 0; i < count; i++)
    {
        output[i] =
            temp[count - i - 1];
    }

    output[count] = 0;
}

/* ================================================================
 * CHECK FOR .G1A
 * ================================================================ */

static int IsG1A(const char *filename)
{
    int length;

    length = StringLength(filename);

    if (length < 4)
        return 0;

    if (filename[length - 4] != '.')
        return 0;

    if (filename[length - 3] != 'g' &&
        filename[length - 3] != 'G')
        return 0;

    if (filename[length - 2] != '1')
        return 0;

    if (filename[length - 1] != 'a' &&
        filename[length - 1] != 'A')
        return 0;

    return 1;
}

/* ================================================================
 * FILE MANAGER - SCAN STORAGE
 * ================================================================ */

static int ScanFiles(void)
{
    FONTCHARACTER searchPath[64];
    FONTCHARACTER foundName[64];

    FILE_INFO info;

    int handle;
    int result;

    g_file_count = 0;

    /*
     * Search:
     *
     * \\fls0\*.*
     */

    MakePath(
        searchPath,
        "\\\\fls0\\*.*"
    );

    result = Bfile_FindFirst(
        searchPath,
        &handle,
        foundName,
        &info
    );

    if (result < 0)
        return 0;

    while (
        result >= 0 &&
        g_file_count < MAX_FILES
    )
    {
        FileEntry *entry;

        entry =
            &g_files[g_file_count];

        FontNameToAscii(
            foundName,
            entry->name,
            MAX_FILENAME
        );

        entry->size =
            info.fsize;

        /*
         * FILE_INFO.type is used here only as a basic indication
         * of a directory/file.
         */

        if (info.type != 0)
            entry->directory = 1;
        else
            entry->directory = 0;

        g_file_count++;

        result = Bfile_FindNext(
            handle,
            foundName,
            &info
        );
    }

    Bfile_FindClose(handle);

    return g_file_count;
}

/* ================================================================
 * FILE MANAGER
 * ================================================================ */

static void FileManager(void)
{
    int selected;
    int running;

    selected = 0;
    running = 1;

    while (running)
    {
        int key;
        int page;
        int start;
        int i;

        ScanFiles();

        if (g_file_count == 0)
        {
            selected = 0;
        }
        else
        {
            if (selected >= g_file_count)
                selected = g_file_count - 1;

            if (selected < 0)
                selected = 0;
        }

        page =
            selected / ITEMS_PER_PAGE;

        start =
            page * ITEMS_PER_PAGE;

        ScreenClear();

        Text(
            1,
            1,
            "FILE MANAGER"
        );

        Text(
            1,
            8,
            "\\fls0\\"
        );

        if (g_file_count == 0)
        {
            Text(
                1,
                25,
                "NO FILES"
            );
        }
        else
        {
            for (i = 0;
                 i < ITEMS_PER_PAGE;
                 i++)
            {
                int index;

                index =
                    start + i;

                if (index >= g_file_count)
                    break;

                if (index == selected)
                {
                    TextInverse(
                        1,
                        16 + i * 7,
                        g_files[index].name
                    );
                }
                else
                {
                    Text(
                        1,
                        16 + i * 7,
                        g_files[index].name
                    );
                }
            }
        }

        Text(
            1,
            59,
            "EXE=INFO EXIT=BACK"
        );

        ScreenDraw();

        key = 0;

        GetKey(
            (unsigned int *)&key
        );

        /* UP */

        if (key == KEY_CTRL_UP)
        {
            if (selected > 0)
                selected--;
        }

        /* DOWN */

        else if (key == KEY_CTRL_DOWN)
        {
            if (selected < g_file_count - 1)
                selected++;
        }

        /* EXIT */

        else if (key == KEY_CTRL_EXIT)
        {
            running = 0;
        }

        /* EXE */

        else if (key == KEY_CTRL_EXE)
        {
            if (g_file_count > 0)
            {
                char sizeText[16];

                UnsignedToString(
                    g_files[selected].size,
                    sizeText
                );

                ScreenClear();

                Text(
                    1,
                    1,
                    "FILE INFORMATION"
                );

                Text(
                    1,
                    14,
                    g_files[selected].name
                );

                Text(
                    1,
                    28,
                    "SIZE:"
                );

                Text(
                    42,
                    28,
                    sizeText
                );

                if (g_files[selected].directory)
                {
                    Text(
                        1,
                        40,
                        "DIRECTORY"
                    );
                }
                else
                {
                    Text(
                        1,
                        40,
                        "FILE"
                    );
                }

                Text(
                    1,
                    58,
                    "EXIT=BACK"
                );

                ScreenDraw();

                WaitKey();
            }
        }
    }
}

/* ================================================================
 * APPLICATION MANAGER - SCAN G1A FILES
 * ================================================================ */

static int ScanApplications(void)
{
    FONTCHARACTER searchPath[64];
    FONTCHARACTER foundName[64];

    FILE_INFO info;

    int handle;
    int result;

    g_app_count = 0;

    /*
     * Search:
     *
     * \\fls0\*.g1a
     */

    MakePath(
        searchPath,
        "\\\\fls0\\*.g1a"
    );

    result = Bfile_FindFirst(
        searchPath,
        &handle,
        foundName,
        &info
    );

    if (result < 0)
        return 0;

    while (
        result >= 0 &&
        g_app_count < MAX_APPS
    )
    {
        char name[32];

        FontNameToAscii(
            foundName,
            name,
            32
        );

        if (IsG1A(name))
        {
            StringCopy(
                g_apps[g_app_count].name,
                name
            );

            g_apps[g_app_count].size =
                info.fsize;

            g_app_count++;
        }

        result = Bfile_FindNext(
            handle,
            foundName,
            &info
        );
    }

    Bfile_FindClose(handle);

    return g_app_count;
}

/* ================================================================
 * G1A LAUNCHER
 *
 * ================================================================
 *
 * THIS IS THE ONLY PART THAT IS NOT IMPLEMENTED YET.
 *
 * The normal public fxlib API does not expose a documented:
 *
 *     RunG1A("GAME.G1A")
 *
 * function.
 *
 * Do NOT put a random syscall number here.
 *
 * We will replace this function once the exact calculator and
 * OS version are known.
 *
 * ================================================================ */

static int LaunchG1A(
    const char *filename
)
{
    ScreenClear();

    Text(
        1,
        1,
        "RUN APPLICATION"
    );

    Text(
        1,
        16,
        filename
    );

    Text(
        1,
        32,
        "LAUNCHER:"
    );

    Text(
        1,
        42,
        "NOT CONFIGURED"
    );

    Text(
        1,
        58,
        "EXIT=BACK"
    );

    ScreenDraw();

    WaitKey();

    return 0;
}

/* ================================================================
 * APPLICATION MANAGER
 * ================================================================ */

static void Applications(void)
{
    int selected;
    int running;

    selected = 0;
    running = 1;

    while (running)
    {
        int key;
        int i;

        ScanApplications();

        if (g_app_count == 0)
            selected = 0;
        else
        {
            if (selected >= g_app_count)
                selected =
                    g_app_count - 1;

            if (selected < 0)
                selected = 0;
        }

        ScreenClear();

        Text(
            1,
            1,
            "APPLICATIONS"
        );

        if (g_app_count == 0)
        {
            Text(
                1,
                22,
                "NO G1A FILES"
            );

            Text(
                1,
                32,
                "FOUND IN STORAGE"
            );
        }
        else
        {
            for (i = 0;
                 i < g_app_count &&
                 i < ITEMS_PER_PAGE;
                 i++)
            {
                if (i == selected)
                {
                    TextInverse(
                        1,
                        11 + i * 8,
                        g_apps[i].name
                    );
                }
                else
                {
                    Text(
                        1,
                        11 + i * 8,
                        g_apps[i].name
                    );
                }
            }
        }

        Text(
            1,
            59,
            "EXE=RUN EXIT=BACK"
        );

        ScreenDraw();

        key = 0;

        GetKey(
            (unsigned int *)&key
        );

        if (key == KEY_CTRL_UP)
        {
            if (selected > 0)
                selected--;
        }

        else if (key == KEY_CTRL_DOWN)
        {
            if (selected < g_app_count - 1)
                selected++;
        }

        else if (key == KEY_CTRL_EXIT)
        {
            running = 0;
        }

        else if (key == KEY_CTRL_EXE)
        {
            if (g_app_count > 0)
            {
                char path[64];
                int p;
                int q;

                /*
                 * Construct:
                 *
                 * \\fls0\APPLICATION.G1A
                 */

                StringCopy(
                    path,
                    "\\\\fls0\\"
                );

                p = StringLength(path);
                q = 0;

                while (
                    g_apps[selected].name[q] != 0 &&
                    p < 62
                )
                {
                    path[p] =
                        g_apps[selected].name[q];

                    p++;
                    q++;
                }

                path[p] = 0;

                LaunchG1A(path);
            }
        }
    }
}

/* ================================================================
 * STORAGE INFORMATION
 * ================================================================ */

static void StorageInformation(void)
{
    int freeBytes;
    char text[20];

    ScreenClear();

    Text(
        1,
        1,
        "STORAGE"
    );

    freeBytes = 0;

    if (
        Bfile_GetMediaFree(
            DEVICE_STORAGE,
            &freeBytes
        ) >= 0
    )
    {
        UnsignedToString(
            (unsigned long)freeBytes,
            text
        );

        Text(
            1,
            20,
            "FREE BYTES:"
        );

        Text(
            1,
            30,
            text
        );
    }
    else
    {
        Text(
            1,
            20,
            "UNABLE TO READ"
        );

        Text(
            1,
            30,
            "STORAGE"
        );
    }

    Text(
        1,
        58,
        "EXIT=BACK"
    );

    ScreenDraw();

    WaitKey();
}

/* ================================================================
 * SETTINGS
 * ================================================================ */

static void Settings(void)
{
    int selected;
    int running;

    selected = 0;
    running = 1;

    while (running)
    {
        int key;

        ScreenClear();

        Text(
            1,
            1,
            "SETTINGS"
        );

        if (selected == 0)
            TextInverse(
                1,
                16,
                "DISPLAY"
            );
        else
            Text(
                1,
                16,
                "DISPLAY"
            );

        if (selected == 1)
            TextInverse(
                1,
                26,
                "STARTUP APP"
            );
        else
            Text(
                1,
                26,
                "STARTUP APP"
            );

        if (selected == 2)
            TextInverse(
                1,
                36,
                "RESET"
            );
        else
            Text(
                1,
                36,
                "RESET"
            );

        Text(
            1,
            58,
            "EXIT=BACK"
        );

        ScreenDraw();

        key = 0;

        GetKey(
            (unsigned int *)&key
        );

        if (key == KEY_CTRL_UP)
        {
            if (selected > 0)
                selected--;
        }

        else if (key == KEY_CTRL_DOWN)
        {
            if (selected < 2)
                selected++;
        }

        else if (key == KEY_CTRL_EXIT)
        {
            running = 0;
        }
    }
}

/* ================================================================
 * ABOUT
 * ================================================================ */

static void About(void)
{
    ScreenClear();

    Text(
        1,
        1,
        "MINIOS"
    );

    Text(
        1,
        12,
        "MINI DESKTOP"
    );

    Text(
        1,
        24,
        "VERSION 0.1"
    );

    Text(
        1,
        36,
        "CASIO HOMEBREW"
    );

    Text(
        1,
        46,
        "LEGACY SH SDK"
    );

    Text(
        1,
        58,
        "EXIT=BACK"
    );

    ScreenDraw();

    WaitKey();
}

/* ================================================================
 * DESKTOP
 * ================================================================ */

static void Desktop(void)
{
    const char *menu[6];

    int selected;
    int running;

    menu[0] = "FILE MANAGER";
    menu[1] = "APPLICATIONS";
    menu[2] = "STORAGE";
    menu[3] = "SETTINGS";
    menu[4] = "ABOUT";
    menu[5] = "EXIT";

    selected = 0;
    running = 1;

    while (running)
    {
        int key;
        int i;

        ScreenClear();

        /*
         * Header
         */

        Text(
            1,
            1,
            "MINIOS"
        );

        Text(
            96,
            1,
            "0.1"
        );

        /*
         * Menu
         */

        for (i = 0; i < 6; i++)
        {
            if (i == selected)
            {
                TextInverse(
                    5,
                    10 + i * 8,
                    menu[i]
                );
            }
            else
            {
                Text(
                    5,
                    10 + i * 8,
                    menu[i]
                );
            }
        }

        ScreenDraw();

        key = 0;

        GetKey(
            (unsigned int *)&key
        );

        if (key == KEY_CTRL_UP)
        {
            if (selected > 0)
                selected--;
        }

        else if (key == KEY_CTRL_DOWN)
        {
            if (selected < 5)
                selected++;
        }

        else if (key == KEY_CTRL_EXE)
        {
            switch (selected)
            {
                case 0:
                    FileManager();
                    break;

                case 1:
                    Applications();
                    break;

                case 2:
                    StorageInformation();
                    break;

                case 3:
                    Settings();
                    break;

                case 4:
                    About();
                    break;

                case 5:
                    running = 0;
                    break;
            }
        }
    }
}

/* ================================================================
 * CASIO ADD-IN ENTRY POINT
 * ================================================================ */

int AddIn_main(
    int isAppli,
    unsigned short OptionNum
)
{
    /*
     * Start MiniOS.
     */

    Desktop();

    /*
     * Clean display before returning to Casio OS.
     */

    ScreenClear();
    ScreenDraw();

    return 1;
}

/* ================================================================
 * INITIALIZATION
 * ================================================================ */

#pragma section _BR_Size
unsigned long BR_Size;
#pragma section

#pragma section _TOP

int InitializeSystem(
    int isAppli,
    unsigned short OptionNum
)
{
    return INIT_ADDIN_APPLICATION(
        isAppli,
        OptionNum
    );
}

#pragma section
