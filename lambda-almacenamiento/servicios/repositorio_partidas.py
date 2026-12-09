"""Inserción idempotente de resúmenes en DynamoDB."""

from botocore.exceptions import ClientError


class RepositorioPartidas:
    """Conserva el primer resumen válido para la clave de la partida."""

    def __init__(self, tabla):
        self.tabla = tabla

    def guardar(self, item):
        try:
            self.tabla.put_item(
                Item=item, ConditionExpression="attribute_not_exists(thingName)"
            )
        except ClientError as error:
            if error.response["Error"]["Code"] == "ConditionalCheckFailedException":
                return False
            raise
        return True
