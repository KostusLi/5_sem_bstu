using ClinicCleanApp.Domain;

namespace ClinicCleanApp.Application;

public sealed record WorkloadComparison(
    List<Dictionary<string, object?>> Rows, double OffMs, double EnabledMs, int Samples, bool SameResults);

public interface IClinicRepository
{
    Task<AuthResponse> AuthenticateAsync(LoginRequest req);
    Task ChangePasswordAsync(string role, ChangePasswordRequest req);
    Task<List<Dictionary<string, object?>>> GetPricelistAsync(string role, int? specialtyId);
    Task<List<Dictionary<string, object?>>> GetGeneralScheduleAsync(string role, DateTime from, DateTime to, int? specialtyId, int? doctorId, string? status);
    Task<List<Dictionary<string, object?>>> GetSpecialtiesAsync(string role);
    Task<List<Dictionary<string, object?>>> GetDoctorsAsync(string role, int? specialtyId);

    Task<List<Dictionary<string, object?>>> GetStaffListAsync();
    Task<int> AddStaffUserAsync(AddStaffRequest req);
    Task UpdateStaffUserAsync(UpdateStaffRequest req);
    Task DeactivateStaffUserAsync(int userId);
    Task<int> AddServiceAsync(ServiceRequest req);
    Task UpdateServiceAsync(ServiceRequest req);
    Task DeleteServiceAsync(int serviceId);

    Task<(List<Dictionary<string, object?>> Rows, double ElapsedMs)> GetFinancialReportAsync(DateTime from, DateTime to);
    Task<WorkloadComparison> CompareWorkloadAsync(DateTime from, DateTime to, CancellationToken cancellationToken);
    Task<(List<Dictionary<string, object?>> Rows, double ElapsedMs)> GetDoctorWorkloadReportAsync(DateTime from, DateTime to);
    Task<(List<Dictionary<string, object?>> Rows, double ElapsedMs)> GetServiceTrendsReportAsync(int yearPrev, int yearCurr);

    Task<string> ExportPricelistJsonAsync(string filename);
    Task<string> ExportMedcardsJsonAsync(int? patientId, DateTime from, DateTime to, string filename);
    Task<int> ImportPricelistFromFileAsync(string filename);
    Task<int> ImportPricelistFromClobAsync(string jsonContent);

    Task<List<Dictionary<string, object?>>> GetPersonalScheduleAsync(int doctorId, DateTime from, DateTime to);
    Task<List<Dictionary<string, object?>>> GetDoctorServicesAsync(int doctorId);
    Task AddRenderedServiceAsync(AddRenderedServiceRequest req);
    Task RemoveRenderedServiceAsync(int doctorId, int appointmentId, int serviceId);
    Task<List<Dictionary<string, object?>>> GetAppointmentServicesAsync(int appointmentId);
    Task CompleteAppointmentAsync(CompleteAppointmentRequest req);
    Task<List<Dictionary<string, object?>>> GetPatientMedicalCardAsync(int patientId);
    Task UpdateMedicalRecordAsync(int doctorId, UpdateMedicalRecordRequest req);
    Task<List<Dictionary<string, object?>>> DoctorSearchPatientsAsync(string? query);

    Task<int> RegisterPatientAsync(RegisterPatientRequest req);
    Task<List<Dictionary<string, object?>>> RegistrarSearchPatientsAsync(string? query);
    Task BookAppointmentAsync(BookSlotRequest req);
    Task CancelAppointmentAsync(int appointmentId);
    Task WithdrawSlotAsync(int appointmentId);
    Task RestoreSlotAsync(int appointmentId);
    Task MarkNoShowAsync(int appointmentId, int? doctorId = null);
    Task<List<Dictionary<string, object?>>> GetUnbilledAppointmentsAsync();
    Task<int> CreateInvoiceAsync(CreateInvoiceRequest req);
    Task ConfirmPaymentAsync(int paymentId);
    Task<List<Dictionary<string, object?>>> GetInvoicesAsync(int? patientId, string? status);
}
