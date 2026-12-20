locals {
  name = "quantflow-var${var.variant}"
  # Метки для учёта затрат и владения; назначаются каждому ресурсу явно
  tags = { Project = "quantflow", Variant = var.variant, ManagedBy = "terraform" }
}

# ============ Хранилище сырых данных (зоны озера: raw/ и curated/, занятие 7) ============
resource "aws_s3_bucket" "raw" {
  # Принятые риски — те же, что у хранилища отчётов (обоснование: docs/decisions.md, запись 12)
  #checkov:skip=CKV_AWS_18:журнал доступа ведётся централизованно (CloudTrail), отдельное хранилище журналов не создаётся
  #checkov:skip=CKV_AWS_144:межрегиональная репликация избыточна: сырые котировки воспроизводимы генератором по зерну
  #checkov:skip=CKV_AWS_145:для сырых котировок достаточно SSE-S3 (AES256); конверт KMS применяется к отчётам (занятие 12)
  #checkov:skip=CKV2_AWS_62:уведомления о событиях хранилища не используются, данные приходят через поток
  bucket = "${local.name}-raw"
  tags   = local.tags
}

resource "aws_s3_bucket_versioning" "raw" {
  bucket = aws_s3_bucket.raw.id
  versioning_configuration { status = "Enabled" }
}

resource "aws_s3_bucket_server_side_encryption_configuration" "raw" {
  bucket = aws_s3_bucket.raw.id
  rule {
    apply_server_side_encryption_by_default { sse_algorithm = "AES256" }
  }
}

resource "aws_s3_bucket_public_access_block" "raw" {
  bucket                  = aws_s3_bucket.raw.id
  block_public_acls       = true
  block_public_policy     = true
  ignore_public_acls      = true
  restrict_public_buckets = true
}

resource "aws_s3_bucket_lifecycle_configuration" "raw" {
  bucket = aws_s3_bucket.raw.id
  rule {
    id     = "raw-to-ia"
    status = "Enabled"
    filter { prefix = "raw/" }
    transition {
      days          = var.archive_after_days
      storage_class = "STANDARD_IA"
    }
  }
  rule {
    id     = "abort-incomplete-uploads"
    status = "Enabled"
    filter {}
    abort_incomplete_multipart_upload { days_after_initiation = var.abort_upload_days }
  }
}

# ============ Хранилище отчётов ============
resource "aws_s3_bucket" "reports" {
  #checkov:skip=CKV_AWS_18:журнал доступа ведётся централизованно (CloudTrail), отдельное хранилище журналов не создаётся
  #checkov:skip=CKV_AWS_144:межрегиональная репликация избыточна: отчёт пересчитывается из озера за минуты
  #checkov:skip=CKV_AWS_145:содержимое отчёта шифруется конвертом KMS в приложении (занятие 12), на стороне хранилища достаточно SSE-S3
  #checkov:skip=CKV2_AWS_62:уведомления о событиях хранилища не используются
  bucket = "${local.name}-reports"
  tags   = local.tags
}

resource "aws_s3_bucket_versioning" "reports" {
  bucket = aws_s3_bucket.reports.id
  versioning_configuration { status = "Enabled" }
}

resource "aws_s3_bucket_server_side_encryption_configuration" "reports" {
  bucket = aws_s3_bucket.reports.id
  rule {
    apply_server_side_encryption_by_default { sse_algorithm = "AES256" }
  }
}

resource "aws_s3_bucket_public_access_block" "reports" {
  bucket                  = aws_s3_bucket.reports.id
  block_public_acls       = true
  block_public_policy     = true
  ignore_public_acls      = true
  restrict_public_buckets = true
}

resource "aws_s3_bucket_lifecycle_configuration" "reports" {
  bucket = aws_s3_bucket.reports.id
  rule {
    id     = "archive-reports"
    status = "Enabled"
    filter { prefix = "reports/" }
    transition {
      days          = var.archive_after_days
      storage_class = "STANDARD_IA"
    }
    expiration { days = var.reports_expire_days }
  }
  rule {
    id     = "abort-incomplete-uploads"
    status = "Enabled"
    filter {}
    abort_incomplete_multipart_upload { days_after_initiation = var.abort_upload_days }
  }
}

# ============ Таблица итогов окон (занятия 10–11) ============
resource "aws_dynamodb_table" "windows" {
  #checkov:skip=CKV_AWS_119:ключ AWS, управляемый сервисом, достаточен: итоги окон пересчитываются из потока
  name         = "${local.name}-windows"
  billing_mode = "PAY_PER_REQUEST"
  tags         = local.tags
  point_in_time_recovery { enabled = true }
  hash_key  = "symbol"
  range_key = "window_start"
  attribute {
    name = "symbol"
    type = "S"
  }
  attribute {
    name = "window_start"
    type = "N"
  }
}

# ============ Очередь заданий с очередью «мёртвых писем» ============
resource "aws_sqs_queue" "dlq" {
  name                    = "${local.name}-jobs-dlq"
  sqs_managed_sse_enabled = true
  tags                    = local.tags
}

resource "aws_sqs_queue" "jobs" {
  name                       = "${local.name}-jobs"
  visibility_timeout_seconds = var.visibility_timeout
  sqs_managed_sse_enabled    = true
  tags                       = local.tags
  # Политикой перенаправления управляет отдельный ресурс ниже, поэтому здесь её не сравниваем
  lifecycle {
    ignore_changes = [redrive_policy]
  }
}

# Сообщение, не обработанное за var.max_receive_count попыток, переносится в очередь недоставленных
resource "aws_sqs_queue_redrive_policy" "jobs" {
  queue_url = aws_sqs_queue.jobs.id
  redrive_policy = jsonencode({
    deadLetterTargetArn = aws_sqs_queue.dlq.arn
    maxReceiveCount     = var.max_receive_count
  })
}

# ============ Оповещения: тема → очередь (занятие 10) ============
resource "aws_sns_topic" "alerts" {
  name              = "${local.name}-alerts"
  kms_master_key_id = var.sns_kms_key
  tags              = local.tags
}

resource "aws_sqs_queue" "alerts" {
  name                    = "${local.name}-alerts"
  sqs_managed_sse_enabled = true
  tags                    = local.tags
  # Политикой доступа управляет отдельный ресурс aws_sqs_queue_policy ниже
  lifecycle {
    ignore_changes = [policy]
  }
}

# Без этой политики очередь отвергает сообщения темы: публиковать в неё может только эта тема
data "aws_iam_policy_document" "alerts_queue" {
  statement {
    sid       = "FromAlertsTopic"
    actions   = ["sqs:SendMessage"]
    resources = [aws_sqs_queue.alerts.arn]
    principals {
      type        = "Service"
      identifiers = ["sns.amazonaws.com"]
    }
    condition {
      test     = "ArnEquals"
      variable = "aws:SourceArn"
      values   = [aws_sns_topic.alerts.arn]
    }
  }
}

resource "aws_sqs_queue_policy" "alerts" {
  queue_url = aws_sqs_queue.alerts.id
  policy    = data.aws_iam_policy_document.alerts_queue.json
}

resource "aws_sns_topic_subscription" "alerts" {
  topic_arn = aws_sns_topic.alerts.arn
  protocol  = "sqs"
  endpoint  = aws_sqs_queue.alerts.arn
}

# ============ Роль приложения: ровно четыре права ============
data "aws_iam_policy_document" "assume" {
  statement {
    actions = ["sts:AssumeRole"]
    principals {
      type        = "Service"
      identifiers = ["ecs-tasks.amazonaws.com"]
    }
  }
}

resource "aws_iam_role" "app" {
  name               = "${local.name}-app"
  assume_role_policy = data.aws_iam_policy_document.assume.json
  tags               = local.tags
}

data "aws_iam_policy_document" "app" {
  statement {
    sid       = "ReadRaw"
    actions   = ["s3:GetObject"]
    resources = ["${aws_s3_bucket.raw.arn}/*"]
  }
  statement {
    sid       = "WriteReports"
    actions   = ["s3:PutObject"]
    resources = ["${aws_s3_bucket.reports.arn}/reports/*"]
  }
  statement {
    sid       = "WriteWindows"
    actions   = ["dynamodb:PutItem"]
    resources = [aws_dynamodb_table.windows.arn]
  }
  statement {
    # Приём = получить и подтвердить обработку; без DeleteMessage сообщение вернётся
    # и после var.max_receive_count попыток уйдёт в очередь недоставленных
    sid       = "ReceiveJobs"
    actions   = ["sqs:ReceiveMessage", "sqs:DeleteMessage"]
    resources = [aws_sqs_queue.jobs.arn]
  }
}

resource "aws_iam_role_policy" "app" {
  name   = "least-privilege"
  role   = aws_iam_role.app.id
  policy = data.aws_iam_policy_document.app.json
}
