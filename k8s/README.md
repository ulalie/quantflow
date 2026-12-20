# Развёртывание в кластере (занятие 15)

```bash
kind create cluster --name quantflow --config kind-cluster.yaml
docker compose build indicators-api-secure            # образ quantflow/indicators-api-secure:var12
kind load docker-image quantflow/indicators-api-secure:var12 --name quantflow
kubectl create secret generic indicators-jwt --from-literal=JWT_SECRET="$(grep ^JWT_SECRET= .env | cut -d= -f2-)"
kubectl apply -f k8s/
kubectl rollout status deployment/indicators-api
curl -s localhost:30080/health
kind delete cluster --name quantflow                 # после работы
```

TLS в кластере снимается на входе (в облаке — ALB с сертификатом ACM), поэтому поды слушают HTTP :8080. Токен JWT и ограничение частоты остаются включены. Метрики сервиса отдаёт `GET /metrics` в формате Prometheus, загрузку подов — metrics-server (`kubectl top pods`).
