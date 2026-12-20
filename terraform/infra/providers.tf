provider "aws" {
  region     = var.aws_region
  access_key = "test"
  secret_key = "test"

  # Режим работы с эмулятором: не проверять учётные данные и не обращаться к метаданным EC2
  skip_credentials_validation = true
  skip_requesting_account_id  = true
  skip_metadata_api_check     = true
  s3_use_path_style           = true

  endpoints {
    s3       = var.aws_endpoint
    dynamodb = var.aws_endpoint
    sqs      = var.aws_endpoint
    sns      = var.aws_endpoint # тема оповещений; без этой строки провайдер пошёл бы в настоящий AWS
    iam      = var.aws_endpoint
    sts      = var.aws_endpoint
  }
}

provider "docker" {} # сокет Docker берётся из DOCKER_HOST или по умолчанию
