#include <fltKernel.h>
#include <ntstrsafe.h>

DRIVER_INITIALIZE DriverEntry;
static PFLT_FILTER Filter;
static PDRIVER_OBJECT Driver;

static void LogEvent(PCWSTR operation, PUNICODE_STRING name)
{
    WCHAR text[80];
    SIZE_T len;
    SIZE_T size;
    PIO_ERROR_LOG_PACKET p;
    UNICODE_STRING part = *name;

    if (part.Length > 60 * sizeof(WCHAR))
        part.Length = 60 * sizeof(WCHAR);

    if (!NT_SUCCESS(RtlStringCchPrintfW(text, RTL_NUMBER_OF(text),
        L"%s %wZ", operation, &part)))
        return;

    if (!NT_SUCCESS(RtlStringCchLengthW(text, RTL_NUMBER_OF(text), &len)))
        return;

    len = (len + 1) * sizeof(WCHAR);
    size = sizeof(IO_ERROR_LOG_PACKET) + len;
    if (size > ERROR_LOG_MAXIMUM_SIZE || size > MAXUCHAR)
        return;

    p = IoAllocateErrorLogEntry(Driver, (UCHAR)size);
    if (!p)
        return;

    RtlZeroMemory(p, size);
    p->ErrorCode = (NTSTATUS)0x60000009;
    p->NumberOfStrings = 1;
    p->StringOffset = sizeof(IO_ERROR_LOG_PACKET);
    RtlCopyMemory((PUCHAR)p + p->StringOffset, text, len);
    IoWriteErrorLogEntry(p);
}

static void Inspect(PFLT_CALLBACK_DATA data,
    PCFLT_RELATED_OBJECTS objects, BOOLEAN create)
{
    UNICODE_STRING dir = RTL_CONSTANT_STRING(L"\\Users\\User-c066fbe2\\Lab09Test\\");
    PFLT_FILE_NAME_INFORMATION name;
    FILE_STANDARD_INFORMATION info;
    NTSTATUS status;

    if (KeGetCurrentIrql() != PASSIVE_LEVEL || KeAreAllApcsDisabled() ||
        IoGetTopLevelIrp() != NULL || !objects->FileObject)
        return;

    status = FltGetFileNameInformation(data,
        FLT_FILE_NAME_NORMALIZED | FLT_FILE_NAME_QUERY_DEFAULT, &name);
    if (!NT_SUCCESS(status))
        return;

    UNICODE_STRING plain = dir;
    plain.Length -= sizeof(WCHAR);
    if (NT_SUCCESS(FltParseFileNameInformation(name)) &&
        (RtlEqualUnicodeString(&name->ParentDir, &dir, TRUE) ||
            RtlEqualUnicodeString(&name->ParentDir, &plain, TRUE)) &&
        name->FinalComponent.Length && !name->Stream.Length)
    {
        status = FltQueryInformationFile(objects->Instance,
            objects->FileObject, &info, sizeof(info),
            FileStandardInformation, NULL);

        if (NT_SUCCESS(status) && !info.Directory)
        {
            if (create)
                LogEvent(L"CREATE", &name->FinalComponent);
            else if (info.DeletePending || objects->FileObject->DeletePending ||
                FlagOn(objects->FileObject->Flags, FO_DELETE_ON_CLOSE))
                LogEvent(L"DELETE_PENDING", &name->FinalComponent);
        }
    }
    FltReleaseFileNameInformation(name);
}

static FLT_PREOP_CALLBACK_STATUS PreCreate(PFLT_CALLBACK_DATA data,
    PCFLT_RELATED_OBJECTS objects, PVOID* context)
{
    UNREFERENCED_PARAMETER(data);
    UNREFERENCED_PARAMETER(objects);
    *context = NULL;
    return FLT_PREOP_SUCCESS_WITH_CALLBACK;
}

static FLT_POSTOP_CALLBACK_STATUS PostCreate(PFLT_CALLBACK_DATA data,
    PCFLT_RELATED_OBJECTS objects, PVOID context, FLT_POST_OPERATION_FLAGS flags)
{
    UNREFERENCED_PARAMETER(context);
    if (!(flags & FLTFL_POST_OPERATION_DRAINING) &&
        data->IoStatus.Status == STATUS_SUCCESS &&
        data->IoStatus.Information == FILE_CREATED)
        Inspect(data, objects, TRUE);

    return FLT_POSTOP_FINISHED_PROCESSING;
}

static FLT_PREOP_CALLBACK_STATUS PreCleanup(PFLT_CALLBACK_DATA data,
    PCFLT_RELATED_OBJECTS objects, PVOID* context)
{
    UNREFERENCED_PARAMETER(context);
    Inspect(data, objects, FALSE);
    return FLT_PREOP_SUCCESS_NO_CALLBACK;
}

static NTSTATUS Unload(FLT_FILTER_UNLOAD_FLAGS flags)
{
    UNREFERENCED_PARAMETER(flags);
    FltUnregisterFilter(Filter);
    return STATUS_SUCCESS;
}

static NTSTATUS Detach(PCFLT_RELATED_OBJECTS objects,
    FLT_INSTANCE_QUERY_TEARDOWN_FLAGS flags)
{
    UNREFERENCED_PARAMETER(objects);
    UNREFERENCED_PARAMETER(flags);
    return STATUS_SUCCESS;
}

static const FLT_OPERATION_REGISTRATION Ops[] = {
    { IRP_MJ_CREATE, 0, PreCreate, PostCreate, NULL },
    { IRP_MJ_CLEANUP, 0, PreCleanup, NULL, NULL },
    { IRP_MJ_OPERATION_END }
};

static const FLT_REGISTRATION Registration = {
    sizeof(FLT_REGISTRATION), FLT_REGISTRATION_VERSION,
    0, NULL, Ops, Unload, NULL, Detach
};

NTSTATUS DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING path)
{
    NTSTATUS status;
    UNREFERENCED_PARAMETER(path);
    Driver = driver;
    status = FltRegisterFilter(driver, &Registration, &Filter);
    if (!NT_SUCCESS(status))
        return status;

    status = FltStartFiltering(Filter);
    if (!NT_SUCCESS(status))
        FltUnregisterFilter(Filter);
    return status;
}
