# Развёртывание приложения тем же инструментом: контейнер indicators-api на локальном Docker
resource "docker_image" "api" {
  name         = var.app_image
  keep_locally = true # образ собран заранее (docker compose build indicators-api) и не удаляется при destroy
}

resource "docker_container" "api" {
  name  = "${local.name}-api"
  image = docker_image.api.image_id
  env = [
    "SYMBOL=${var.symbol}",
    "SEED=${var.seed}",
    "BASE=${var.base}",
    "STEP=${var.step}",
    "INTERVAL=${var.interval}",
  ]
  ports {
    internal = 8080
    external = var.app_port
  }
}
