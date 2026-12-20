# Инфраструктура проекта как код (занятие 14)

Описание: `infra/`. Параметры варианта 12 стоят по умолчанию в `variables.tf`. Ресурсов 22: два хранилища со свойствами, таблица итогов, очередь заданий с очередью недоставленных, тема и очередь оповещений с подпиской и политикой, роль с политикой наименьших прав, образ и контейнер `indicators-api`.

```bash
docker compose up -d moto                     # эмулятор AWS на :5001 (compose.yaml)
docker compose build indicators-api           # образ quantflow/indicators-api:var12
export AWS_ACCESS_KEY_ID=test AWS_SECRET_ACCESS_KEY=test AWS_DEFAULT_REGION=us-east-1
cd terraform/infra
terraform init
terraform plan -out=plan.tfplan && terraform apply plan.tfplan
terraform plan -detailed-exitcode             # 0 — изменений нет
checkov -d . --compact --quiet --framework terraform --skip-download
terraform destroy -auto-approve
```

Выводы плана, применения, расхождения, статического анализа и удаления лежат в `reports/terraform/`. Стоимость — в `docs/cost.md`, принятые пропуски проверок — в `docs/decisions.md` (запись 12).
