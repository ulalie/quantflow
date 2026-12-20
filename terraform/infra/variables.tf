# Все изменяемые значения проекта вынесены сюда; значения по умолчанию — вариант 12.

variable "variant" {
  description = "Номер варианта (две цифры); входит в имя каждого ресурса"
  type        = string
  default     = "12"
}

variable "aws_endpoint" {
  description = "Адрес эмулятора AWS API (moto из compose.yaml); для реального облака блок endpoints удаляется"
  type        = string
  default     = "http://127.0.0.1:5001"
}

variable "aws_region" {
  description = "Регион эмулятора; в облаке проекта — eu-south-1"
  type        = string
  default     = "us-east-1"
}

# ---------- хранилища ----------
variable "archive_after_days" {
  description = "Через сколько дней объекты переводятся в STANDARD_IA (вариант 12 — 30)"
  type        = number
  default     = 30
}

variable "reports_expire_days" {
  description = "Срок хранения отчётов, дней"
  type        = number
  default     = 365
}

variable "abort_upload_days" {
  description = "Через сколько дней удаляются незавершённые составные загрузки"
  type        = number
  default     = 7
}

# ---------- очереди ----------
variable "max_receive_count" {
  description = "Попыток обработки до переноса в очередь недоставленных (вариант 12 — 3)"
  type        = number
  default     = 3
}

variable "visibility_timeout" {
  description = "Время невидимости принятого сообщения, с"
  type        = number
  default     = 60
}

variable "sns_kms_key" {
  description = "Ключ шифрования темы оповещений"
  type        = string
  default     = "alias/aws/sns"
}

# ---------- приложение ----------
variable "app_image" {
  description = "Образ сервиса показателей (собирается docker compose build indicators-api)"
  type        = string
  default     = "quantflow/indicators-api:var12"
}

variable "app_port" {
  description = "Порт приложения на хосте (вариант 12 — 8012)"
  type        = number
  default     = 8012
}

variable "symbol" {
  type    = string
  default = "LIMA"
}

variable "seed" {
  type    = number
  default = 1444
}

variable "base" {
  type    = number
  default = 14000
}

variable "step" {
  type    = number
  default = 6
}

variable "interval" {
  type    = number
  default = 250
}
