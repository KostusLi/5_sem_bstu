using System.Text.Json.Serialization;

namespace ClinicCleanApp.Domain;

public record LoginRequest(string Login, string Password);

public record AuthResponse(
    int UserId,
    string RoleName,
    string FullName,
    int? DoctorId
);

public record ChangePasswordRequest(
    int UserId,
    string OldPassword,
    string NewPassword
);

public record AddStaffRequest(
    string RoleName,
    string Login,
    string Password,
    string FullName,
    string Phone,
    int? SpecialtyId
);

public record UpdateStaffRequest(
    int UserId,
    string FullName,
    string Phone,
    int? SpecialtyId,
    int IsActive
);

public record ServiceRequest(
    int? ServiceId,
    int SpecialtyId,
    string ServiceName,
    [property: JsonRequired] decimal Price
);

public record RegisterPatientRequest(
    string FullName,
    DateTime BirthDate,
    string Phone,
    string PolicyNumber
);

public record BookSlotRequest(int AppointmentId, int PatientId);

public record CreateInvoiceRequest(int AppointmentId, decimal DiscountPercent);

public record AddRenderedServiceRequest(
    int DoctorId,
    int AppointmentId,
    int ServiceId,
    int Quantity
);

public record CompleteAppointmentRequest(
    int DoctorId,
    int AppointmentId,
    string Complaints,
    string Diagnosis,
    string Prescriptions,
    string? AnalysesJson
);

public record UpdateMedicalRecordRequest(
    int AppointmentId,
    string Complaints,
    string Diagnosis,
    string Prescriptions,
    string? AnalysesJson,
    bool ReplaceAnalyses = false
);

public record JsonImportRequest(string? Filename, string? JsonContent);
