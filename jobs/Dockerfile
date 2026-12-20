FROM python:3.12-slim
RUN pip install --no-cache-dir boto3==1.43.99
WORKDIR /job
COPY tickgen.py reporter.py ./
CMD ["python", "reporter.py"]
