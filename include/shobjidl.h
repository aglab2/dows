#pragma once

typedef struct IShellFolder IShellFolder;
typedef struct IShellItem IShellItem;
typedef struct IShellLinkW IShellLinkW;
typedef struct IShellView IShellView;
typedef IShellFolder *LPSHELLFOLDER;
typedef struct IContextMenuCB IContextMenuCB;
typedef struct IContextMenu IContextMenu;

typedef ULONG SFGAOF;
typedef GUID SHELLVIEWID;

typedef enum FOLDERVIEWMODE {
    FVM_AUTO = -1,
    FVM_ICON = 1,
    FVM_FIRST = FVM_ICON,
    FVM_SMALLICON = 2,
    FVM_LIST = 3,
    FVM_DETAILS = 4,
    FVM_THUMBNAIL = 5,
    FVM_TILE = 6,
    FVM_THUMBSTRIP = 7,
    FVM_CONTENT = 8,
    FVM_LAST = FVM_CONTENT
} FOLDERVIEWMODE;
